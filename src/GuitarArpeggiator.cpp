// GuitarArpeggiator.cpp
// SPDX-License-Identifier: GPL-3.0-only
//
// Current implementation stage:
// - real-time rolling stereo capture and independent slice playback
// - MPC transport and guitar transient triggering
// - transport-synchronised pattern length/direction, probability, gate and ratchets
// - click-safe fades, freeze, dry/wet and output level
//
// Pitch/time processing, audible scale-degree rendering and polyphonic voice
// separation remain separate stages. Pattern degree data is currently stored
// but not yet rendered as pitch changes.

#include "mpc_plugin.h"
#include "PatternSequencer.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

enum ParamIndex
{
    kMix = 0,       // Parameter 0 must remain harmless when the host nudges it.
    kLookback,
    kSlice,
    kRate,
    kTrigger,
    kSensitivity,
    kFreeze,
    kOutput,
    kPatternLength,
    kDirection
};

constexpr int kMaxChannels = 2;
static float clamp01(float x)
{
    return mpc::clamp(x, 0.0f, 1.0f);
}

static double rateToBeats(int rate)
{
    switch (rate)
    {
        case 0: return 1.0;     // quarter
        case 1: return 0.5;     // eighth
        case 2: return 0.25;    // sixteenth
        default: return 0.125;  // thirty-second
    }
}

} // namespace

class GuitarArpeggiator : public mpc::Plugin
{
public:
    GuitarArpeggiator() : mpc::Plugin(makeInfo())
    {
        // Parameter 0 is intentionally Mix: MPC toggles it during prepare.
        addParam(mpc::floatParam("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        addParam(mpc::logParam("lookback", "Lookback", 20.0f, 1800.0f, 180.0f, "ms", 0));
        addParam(mpc::logParam("slice", "Slice", 20.0f, 1000.0f, 160.0f, "ms", 0));
        addParam(mpc::choiceParam("rate", "Rate", {"1/4", "1/8", "1/16", "1/32"}, 2));
        addParam(mpc::choiceParam("trigger", "Trigger", {"MPC", "Guitar", "Both"}, 2));
        addParam(mpc::floatParam("sensitivity", "Sensitivity", 0.0f, 100.0f, 60.0f, "%", 0));
        addParam(mpc::boolParam("freeze", "Freeze", false));
        addParam(mpc::floatParam("output", "Output", 0.0f, 150.0f, 100.0f, "%", 0));
        addParam(mpc::choiceParam("patternLength", "Pattern Length", {"8", "16", "24", "32"}, 1));
        addParam(mpc::choiceParam("direction", "Direction", {"Forward", "Reverse", "Ping-Pong", "Random"}, 0));

        // A musical starter contour; scale-degree pitch rendering is a later DSP stage.
        constexpr int degrees[16] = {0, 2, 4, 2, 0, 4, 5, 4, 0, 2, 7, 5, 4, 2, 1, 0};
        for (int i = 0; i < 16; ++i) {
            guitar_arp::PatternStep step;
            step.degree = static_cast<std::int8_t>(degrees[i]);
            step.ratchets = (i == 3 || i == 7 || i == 15) ? 2 : 1;
            step.gate = 88;
            pattern_.setStep(i, step);
        }

        addProgram("Sixteenth Pulse", {100.0f, 180.0f, 160.0f, 2.0f, 2.0f, 60.0f, 0.0f, 100.0f, 1.0f, 0.0f});
        addProgram("Eighth Echo",     {85.0f, 260.0f, 220.0f, 1.0f, 2.0f, 55.0f, 0.0f, 100.0f, 1.0f, 0.0f});
        addProgram("Guitar Trigger",  {100.0f, 180.0f, 140.0f, 2.0f, 1.0f, 48.0f, 0.0f, 100.0f, 1.0f, 0.0f});
        addProgram("Frozen Texture",  {100.0f, 420.0f, 360.0f, 2.0f, 0.0f, 60.0f, 1.0f, 100.0f, 1.0f, 0.0f});
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sampleRate_ = static_cast<float>(sampleRate);
        ringSize_ = std::max(256, static_cast<int>(sampleRate_ * 4.0f) + 1);
        ringL_.assign(static_cast<size_t>(ringSize_), 0.0f);
        ringR_.assign(static_cast<size_t>(ringSize_), 0.0f);
        reset();
    }

    void reset() override
    {
        std::fill(ringL_.begin(), ringL_.end(), 0.0f);
        std::fill(ringR_.begin(), ringR_.end(), 0.0f);
        writePos_ = 0;
        readPos_ = 0.0;
        playbackLength_ = 0;
        playbackAge_ = 0;
        playbackActive_ = false;
        pendingCapture_ = false;
        pendingCountdown_ = 0;
        pendingStartPos_ = 0;
        pendingLength_ = 0;
        lastTransportStep_ = -1;
        ratchetRemaining_ = 0;
        ratchetCountdown_ = 0;
        envelope_ = 0.0f;
        previousEnvelope_ = 0.0f;
        mixCurrent_ = get(kMix) * 0.01f;
        outputCurrent_ = get(kOutput) * 0.01f;
        fadeSamples_ = std::max(16, static_cast<int>(sampleRate_ * 0.003f));
    }

    void process(mpc::ProcessContext& ctx) override
    {
        if (ringSize_ <= 1 || ringL_.empty() || ringR_.empty())
        {
            passthrough(ctx);
            return;
        }

        const float targetMix = clamp01(get(kMix) * 0.01f);
        const float targetOutput = mpc::clamp(get(kOutput) * 0.01f, 0.0f, 1.5f);
        const int triggerMode = getInt(kTrigger);
        const int rateIndex = getInt(kRate);
        static constexpr int patternLengths[4] = {8, 16, 24, 32};
        pattern_.setLength(patternLengths[mpc::clamp(getInt(kPatternLength), 0, 3)]);
        const auto direction = static_cast<guitar_arp::PatternDirection>(
            mpc::clamp(getInt(kDirection), 0, 3));
        const bool freeze = getBool(kFreeze);
        const bool useTransport = (triggerMode == 0 || triggerMode == 2);
        const bool useGuitar = (triggerMode == 1 || triggerMode == 2);

        const int sliceSamples = mpc::clamp(
            static_cast<int>(get(kSlice) * 0.001f * sampleRate_), 32, ringSize_ / 3);
        const int requestedLookback = static_cast<int>(get(kLookback) * 0.001f * sampleRate_);
        const int lookbackSamples = mpc::clamp(
            std::max(requestedLookback, sliceSamples + fadeSamples_),
            sliceSamples + fadeSamples_, ringSize_ - sliceSamples - 1);
        const double stepBeats = rateToBeats(rateIndex);
        const double bpm = (ctx.transport.tempoValid && ctx.transport.bpm > 1.0)
                               ? ctx.transport.bpm : 120.0;
        const double ppqPerSample = bpm / (60.0 * ctx.sampleRate);
        const float sensitivity = get(kSensitivity);
        const float threshold = 0.020f + (100.0f - sensitivity) * 0.00075f;

        const int numChannels = mpc::clamp(ctx.numOutputs, 0, kMaxChannels);
        if (numChannels == 0 || ctx.outputs == nullptr)
            return;

        for (int i = 0; i < ctx.numFrames; ++i)
        {
            // Read all input channels before writing: MPC effects are normally in-place.
            const float inL = (ctx.inputs != nullptr && ctx.numInputs > 0 && ctx.inputs[0] != nullptr)
                                  ? ctx.inputs[0][i] : 0.0f;
            const float inR = (ctx.inputs != nullptr && ctx.numInputs > 1 && ctx.inputs[1] != nullptr)
                                  ? ctx.inputs[1][i] : inL;
            const float monoAbs = 0.5f * (std::fabs(inL) + std::fabs(inR));

            if (!freeze)
            {
                ringL_[static_cast<size_t>(writePos_)] = inL;
                ringR_[static_cast<size_t>(writePos_)] = inR;
                writePos_ = (writePos_ + 1) % ringSize_;
            }

            // Ratchets are scheduled in sample time from the host's current step.
            if (ratchetCountdown_ > 0) {
                --ratchetCountdown_;
                if (ratchetCountdown_ == 0 && ratchetRemaining_ > 0) {
                    startSlice(ratchetLookback_, ratchetSlice_);
                    --ratchetRemaining_;
                    if (ratchetRemaining_ > 0)
                        ratchetCountdown_ = ratchetInterval_;
                }
            }

            // Lightweight envelope follower and rising-edge attack detector.
            const float coeff = (monoAbs > envelope_) ? 0.22f : 0.0025f;
            envelope_ += coeff * (monoAbs - envelope_);
            // Complete a guitar-triggered capture only after its full slice has
            // entered the rolling buffer. This deliberately adds one slice of
            // latency, but guarantees that the replay contains the new attack.
            if (pendingCapture_ && !freeze)
            {
                if (pendingCountdown_ > 0)
                    --pendingCountdown_;
                if (pendingCountdown_ <= 0)
                {
                    readPos_ = static_cast<double>(pendingStartPos_);
                    playbackLength_ = pendingLength_;
                    playbackAge_ = 0;
                    playbackActive_ = true;
                    pendingCapture_ = false;
                }
            }

            const bool guitarAttack = useGuitar && !freeze &&
                                      envelope_ > threshold &&
                                      previousEnvelope_ <= threshold;
            previousEnvelope_ = envelope_;

            if (guitarAttack)
                armGuitarSlice(sliceSamples);

            // Sample-accurate transport step detection. No wall-clock scheduling.
            if (useTransport && ctx.transport.playing && ctx.transport.ppqValid)
            {
                const double ppq = ctx.transport.ppqPos + static_cast<double>(i) * ppqPerSample;
                const long long transportStep = static_cast<long long>(std::floor(ppq / stepBeats));
                if (transportStep != lastTransportStep_)
                {
                    lastTransportStep_ = transportStep;
                    const auto event = pattern_.eventAt(
                        static_cast<std::uint64_t>(std::max<long long>(0, transportStep)),
                        direction);
                    ratchetRemaining_ = 0;
                    ratchetCountdown_ = 0;
                    if (event.fires) {
                        const int stepSamples = std::max(1, static_cast<int>(
                            std::round(stepBeats / ppqPerSample)));
                        const int ratchets = mpc::clamp(event.ratchets, 1, 4);
                        ratchetInterval_ = std::max(1, stepSamples / ratchets);
                        const int gateSamples = std::max(1, std::min(
                            sliceSamples, ratchetInterval_ * mpc::clamp(event.gate, 1, 100) / 100));
                        ratchetLookback_ = lookbackSamples;
                        ratchetSlice_ = gateSamples;
                        startSlice(ratchetLookback_, ratchetSlice_);
                        ratchetRemaining_ = ratchets - 1;
                        if (ratchetRemaining_ > 0)
                            ratchetCountdown_ = ratchetInterval_;
                    }
                }
            }
            else if (!ctx.transport.playing)
            {
                lastTransportStep_ = -1;
            }

            float wetL = 0.0f;
            float wetR = 0.0f;
            if (playbackActive_ && playbackAge_ < playbackLength_)
            {
                int index = static_cast<int>(readPos_);
                index %= ringSize_;
                if (index < 0) index += ringSize_;

                wetL = ringL_[static_cast<size_t>(index)];
                wetR = ringR_[static_cast<size_t>(index)];

                // Short fades at both ends suppress hard discontinuities.
                const int fadeIn = std::min(playbackAge_, fadeSamples_);
                const int fadeOut = std::min(playbackLength_ - playbackAge_, fadeSamples_);
                const float fade = std::min(
                    static_cast<float>(fadeIn) / static_cast<float>(fadeSamples_),
                    static_cast<float>(fadeOut) / static_cast<float>(fadeSamples_));
                wetL *= clamp01(fade);
                wetR *= clamp01(fade);

                readPos_ += 1.0;
                if (readPos_ >= ringSize_) readPos_ -= ringSize_;
                if (readPos_ < 0.0) readPos_ += ringSize_;
                ++playbackAge_;
                if (playbackAge_ >= playbackLength_)
                    playbackActive_ = false;
            }

            // Smooth the two audible global controls without allocating or locking.
            mixCurrent_ += 0.0015f * (targetMix - mixCurrent_);
            outputCurrent_ += 0.0015f * (targetOutput - outputCurrent_);

            const float outL = (inL + (wetL - inL) * mixCurrent_) * outputCurrent_;
            const float outR = (inR + (wetR - inR) * mixCurrent_) * outputCurrent_;
            if (ctx.outputs[0] != nullptr) ctx.outputs[0][i] = outL;
            if (numChannels > 1 && ctx.outputs[1] != nullptr) ctx.outputs[1][i] = outR;
        }
    }

    void parameterChanged(int index, float plainValue) override
    {
        // Deliberately side-effect free. The host toggles parameter 0 during prepare.
        (void)index;
        (void)plainValue;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name = "Guitar Arpeggiator";
        info.vendor = "Guitar Arpeggiator";
        info.uniqueId = MPC_FOURCC('G', 'A', 'r', 'p');
        info.version = 1000;
        info.isInstrument = false;
        info.numInputs = 2;
        info.numOutputs = 2;
        info.tailSamples = 1;
        return info;
    }

    void startSlice(int lookbackSamples, int sliceSamples)
    {
        // Capture a completed region ending before the current write head.
        int start = writePos_ - lookbackSamples - sliceSamples;
        start %= ringSize_;
        if (start < 0) start += ringSize_;

        readPos_ = static_cast<double>(start);
        playbackLength_ = sliceSamples;
        playbackAge_ = 0;
        playbackActive_ = true;
    }

    void armGuitarSlice(int sliceSamples)
    {
        // writePos_ points to the next slot; the attack sample was just written.
        pendingStartPos_ = writePos_ - 1;
        if (pendingStartPos_ < 0) pendingStartPos_ += ringSize_;
        pendingLength_ = sliceSamples;
        pendingCountdown_ = std::max(0, sliceSamples - 1);
        pendingCapture_ = true;
    }

    void passthrough(mpc::ProcessContext& ctx)
    {
        const int channels = mpc::clamp(ctx.numOutputs, 0, kMaxChannels);
        for (int i = 0; i < ctx.numFrames; ++i)
        {
            const float l = (ctx.inputs && ctx.numInputs > 0 && ctx.inputs[0]) ? ctx.inputs[0][i] : 0.0f;
            const float r = (ctx.inputs && ctx.numInputs > 1 && ctx.inputs[1]) ? ctx.inputs[1][i] : l;
            if (channels > 0 && ctx.outputs[0]) ctx.outputs[0][i] = l;
            if (channels > 1 && ctx.outputs[1]) ctx.outputs[1][i] = r;
        }
    }

    float sampleRate_ = 44100.0f;
    int ringSize_ = 0;
    int writePos_ = 0;
    std::vector<float> ringL_;
    std::vector<float> ringR_;

    double readPos_ = 0.0;
    int playbackLength_ = 0;
    int playbackAge_ = 0;
    bool playbackActive_ = false;
    bool pendingCapture_ = false;
    int pendingCountdown_ = 0;
    int pendingStartPos_ = 0;
    int pendingLength_ = 0;
    long long lastTransportStep_ = -1;
    int ratchetRemaining_ = 0;
    int ratchetCountdown_ = 0;
    int ratchetInterval_ = 1;
    int ratchetLookback_ = 0;
    int ratchetSlice_ = 0;
    guitar_arp::PatternSequencer pattern_;

    float envelope_ = 0.0f;
    float previousEnvelope_ = 0.0f;
    float mixCurrent_ = 1.0f;
    float outputCurrent_ = 1.0f;
    int fadeSamples_ = 132;
};

MPC_PLUGIN_ENTRY(GuitarArpeggiator)
