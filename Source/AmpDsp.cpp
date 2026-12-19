#include "AmpDsp.h"

namespace
{
struct ChannelCfg
{
    int stages;
    float gMinDb, gMaxDb;   // gain つまみ 0..10 に対する総ゲイン(dB)
    float bias;             // 真空管風の非対称バイアス
    float preHpf;           // 入力側のタイトさ
    float interHp, interLp; // 段間フィルタ
    float sag;              // パワー管のサグ量
};

const ChannelCfg kCfg[3] = {
    { 1,  0.f, 28.f, 0.03f,  60.f,  40.f, 10000.f, 0.15f },   // Clean
    { 2,  8.f, 46.f, 0.08f,  90.f,  90.f,  7500.f, 0.35f },   // Crunch
    { 3, 18.f, 66.f, 0.12f, 130.f, 150.f,  6500.f, 0.50f },   // Lead
};

inline float dbToLin (float db) { return juce::Decibels::decibelsToGain (db); }
}

void AmpDsp::prepare (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    osFs = sampleRate * 2.0;

    os = std::make_unique<juce::dsp::Oversampling<float>> (
        1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    os->initProcessing ((size_t) maxBlockSize);

    conv.prepare ({ sampleRate, (juce::uint32) maxBlockSize, 1 });

    inputSm.reset (fs, 0.02);   outputSm.reset (fs, 0.02);
    stageGainSm.reset (osFs, 0.02);  masterSm.reset (osFs, 0.02);

    sagAtk = 1.f - std::exp (-1.f / (float) (osFs * 0.005));
    sagRel = 1.f - std::exp (-1.f / (float) (osFs * 0.120));
    gateEnvRel = std::exp (-1.f / (float) (fs * 0.030));
    gateAtk = 1.f - std::exp (-1.f / (float) (fs * 0.002));
    gateRel = 1.f - std::exp (-1.f / (float) (fs * 0.080));

    resetStates();
    jump = true;
    filtersDirty = true;
    setParams (params);
    updateFilters();
}

void AmpDsp::resetStates()
{
    for (auto* f : { &preHpf, &dcBlock, &bassF, &midF, &trebleF, &presenceF,
                     &cabHp, &cabLow, &cabDip, &cabMid, &cabLp1, &cabLp2 })
        f->reset();
    for (int i = 0; i < 3; ++i) { interHp[i].reset(); interLp[i].reset(); }
    gateEnv = 0.f; gateGain = 1.f; gateOpen = false; sagEnv = 0.f;
    if (os) os->reset();
    conv.reset();
    lastCabMode = -1;
}

void AmpDsp::loadIR (const juce::File& f)
{
    conv.loadImpulseResponse (f, juce::dsp::Convolution::Stereo::no,
                              juce::dsp::Convolution::Trim::yes, 0,
                              juce::dsp::Convolution::Normalise::yes);
    irLoaded = true;
}

void AmpDsp::setParams (const AmpParams& p)
{
    const bool toneChanged = p.bass != params.bass || p.mid != params.mid
                          || p.treble != params.treble || p.presence != params.presence
                          || p.channel != params.channel;
    params = p;
    if (toneChanged) filtersDirty = true;

    const auto& c = kCfg[juce::jlimit (0, 2, p.channel)];
    numStages = c.stages;
    bias = c.bias;
    biasOffset = lite::fastTanh (c.bias);
    sagAmt = c.sag * (0.4f + 0.6f * p.master / 10.f);

    const float totalDb = c.gMinDb + (c.gMaxDb - c.gMinDb) * p.gain / 10.f;
    const float stageLin = dbToLin (totalDb / (float) c.stages);
    const float masterLin = 1.f + 0.7f * p.master;   // パワーアンプのドライブ 1..8

    const float tIn = dbToLin (p.inputDb), tOut = dbToLin (p.outputDb);
    if (jump)
    {
        inputSm.setCurrentAndTargetValue (tIn);        outputSm.setCurrentAndTargetValue (tOut);
        stageGainSm.setCurrentAndTargetValue (stageLin); masterSm.setCurrentAndTargetValue (masterLin);
        jump = false;
    }
    else
    {
        inputSm.setTargetValue (tIn);        outputSm.setTargetValue (tOut);
        stageGainSm.setTargetValue (stageLin); masterSm.setTargetValue (masterLin);
    }

    gateOn = p.gateDb > -89.f;
    gateThrOpen = dbToLin (p.gateDb);
    gateThrClose = gateThrOpen * 0.708f;   // -3dB ヒステリシス
}

void AmpDsp::updateFilters()
{
    filtersDirty = false;
    const auto& c = kCfg[juce::jlimit (0, 2, params.channel)];
    const double q = 0.7071;

    preHpf.highpass (fs, c.preHpf, q);
    dcBlock.highpass (fs, 20.0, q);

    for (int i = 0; i < 3; ++i)
    {
        interHp[i].highpass (osFs, c.interHp, q);
        interLp[i].lowpass (osFs, c.interLp, q);
    }

    bassF.lowShelf (osFs, 110.0, 0.6, (params.bass - 5.0) * 2.4);
    midF.peak (osFs, 650.0, 0.7, (params.mid - 5.0) * 2.4);
    trebleF.highShelf (osFs, 3000.0, 0.6, (params.treble - 5.0) * 2.4);
    presenceF.highShelf (osFs, 5500.0, 0.6, params.presence * 0.9);

    // 内蔵キャビネット（4x12 風のおおまかな特性）
    cabHp.highpass (fs, 80.0, 0.7);
    cabLow.peak (fs, 120.0, 0.8, 3.0);
    cabDip.peak (fs, 1100.0, 1.0, -2.0);
    cabMid.peak (fs, 2400.0, 1.0, 4.0);
    cabLp1.lowpass (fs, 5200.0, 0.54);
    cabLp2.lowpass (fs, 5200.0, 1.31);
}

void AmpDsp::process (float* data, int n)
{
    if (filtersDirty) updateFilters();
    bool bad = false;

    // ---- 1) 入力ゲイン → ノイズゲート → タイトHPF（通常レート） ----
    for (int i = 0; i < n; ++i)
    {
        float x = data[i] * inputSm.getNextValue();

        if (gateOn)
        {
            const float a = std::abs (x);
            gateEnv = a > gateEnv ? a : a + (gateEnv - a) * gateEnvRel;
            if (! gateOpen && gateEnv > gateThrOpen)        gateOpen = true;
            else if (gateOpen && gateEnv < gateThrClose)    gateOpen = false;
            const float target = gateOpen ? 1.f : 0.f;
            gateGain += (target - gateGain) * (target > gateGain ? gateAtk : gateRel);
            x *= gateGain;
        }
        data[i] = preHpf.process (x);
    }

    // ---- 2) 2x オーバーサンプリング内で全ての非線形処理 ----
    float* chans[1] = { data };
    juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
    auto up = os->processSamplesUp (block);
    float* u = up.getChannelPointer (0);
    const int un = (int) up.getNumSamples();

    for (int k = 0; k < un; ++k)
    {
        float x = u[k];
        const float g = stageGainSm.getNextValue();

        for (int s = 0; s < numStages; ++s)
        {
            x = lite::fastTanh (x * g + bias) - biasOffset;   // 非対称クリップ（偶数次倍音）
            x = interHp[s].process (x);                       // カップリング・コンデンサ
            x = interLp[s].process (x);                       // 段間ローパス（フィズ抑制）
        }

        x = bassF.process (x);
        x = midF.process (x);
        x = trebleF.process (x);
        x = presenceF.process (x);

        // パワーアンプ：サグ（電源電圧の落ち込み）＋ソフトサチュレーション
        const float m = masterSm.getNextValue();
        const float a = std::abs (x);
        sagEnv += (a > sagEnv ? sagAtk : sagRel) * (a - sagEnv);
        const float sagGain = 1.f / (1.f + sagAmt * sagEnv * m * 0.25f);
        x = lite::fastTanh (x * m * sagGain) / (1.f + 0.3f * (m - 1.f));

        u[k] = x;
    }
    os->processSamplesDown (block);

    // ---- 3) キャビネット ----
    int mode = params.cab;
    if (mode == 2 && ! irLoaded.load()) mode = 1;
    if (mode != lastCabMode)
    {
        if (mode == 2) conv.reset();
        lastCabMode = mode;
    }

    if (mode == 1)
    {
        for (int i = 0; i < n; ++i)
        {
            float x = data[i];
            x = cabHp.process (x);
            x = cabLow.process (x);
            x = cabDip.process (x);
            x = cabMid.process (x);
            x = cabLp1.process (x);
            x = cabLp2.process (x);
            data[i] = x;
        }
    }
    else if (mode == 2)
    {
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        conv.process (ctx);
    }

    // ---- 4) DC除去 → 出力ゲイン ----
    for (int i = 0; i < n; ++i)
    {
        float y = dcBlock.process (data[i]) * outputSm.getNextValue();
        if (! std::isfinite (y)) { y = 0.f; bad = true; }
        data[i] = y;
    }

    if (bad) resetStates();
}
