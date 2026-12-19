#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include "Biquad.h"

struct AmpParams
{
    float inputDb = 0.f, gateDb = -90.f;
    float gain = 5.f, bass = 5.f, mid = 5.f, treble = 5.f, presence = 4.f, master = 4.f;
    float outputDb = -6.f;
    int channel = 1;   // 0 Clean / 1 Crunch / 2 Lead
    int cab = 1;       // 0 Off / 1 Built-in / 2 IR
};

// モノラル処理のアンプ本体。
// 信号経路:
//  Input → Gate → Tight HPF → [2x OS: Preamp(1-3段) → Tone → Presence → Power amp(sag+sat)] → Cab → Output
class AmpDsp
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void setParams (const AmpParams& p);
    void process (float* data, int numSamples);   // numSamples <= maxBlockSize

    float getLatencySamples() const { return os ? os->getLatencyInSamples() : 0.0f; }
    void loadIR (const juce::File& f);
    bool hasIR() const noexcept { return irLoaded.load(); }

private:
    void updateFilters();
    void resetStates();

    using Smooth = juce::SmoothedValue<float>;

    double fs = 44100.0, osFs = 88200.0;
    AmpParams params;
    bool filtersDirty = true, jump = true, gateOn = false;

    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::dsp::Convolution conv;
    std::atomic<bool> irLoaded { false };
    int lastCabMode = -1;

    Smooth inputSm, outputSm, stageGainSm, masterSm;

    // gate
    float gateThrOpen = 0.f, gateThrClose = 0.f, gateEnv = 0.f, gateGain = 1.f;
    float gateEnvRel = 0.f, gateAtk = 0.f, gateRel = 0.f;
    bool gateOpen = false;

    // power amp sag
    float sagEnv = 0.f, sagAtk = 0.f, sagRel = 0.f, sagAmt = 0.f;

    // preamp
    int numStages = 2;
    float bias = 0.f, biasOffset = 0.f;

    lite::Biquad preHpf, dcBlock;
    lite::Biquad interHp[3], interLp[3];
    lite::Biquad bassF, midF, trebleF, presenceF;
    lite::Biquad cabHp, cabLow, cabDip, cabMid, cabLp1, cabLp2;
};
