#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout AmpProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                      NormalisableRange<float> (0.f, 10.f, 0.01f), def));
    };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                      NormalisableRange<float> (lo, hi, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("dB")));
    };

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "channel", 1 }, "Channel",
                                                   StringArray { "Clean", "Crunch", "Lead" }, 1));
    db   ("input",    "Input",  -12.f, 12.f, 0.f);
    db   ("gate",     "Gate",   -90.f, -30.f, -90.f);   // -90 = Off
    knob ("gain",     "Gain",     5.f);
    knob ("bass",     "Bass",     5.f);
    knob ("mid",      "Mid",      5.f);
    knob ("treble",   "Treble",   5.f);
    knob ("presence", "Presence", 4.f);
    knob ("master",   "Master",   4.f);
    db   ("output",   "Output", -24.f, 12.f, -6.f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "cab", 1 }, "Cabinet",
                                                   StringArray { "Off", "Built-in", "IR" }, 1));
    return l;
}

AmpProcessor::AmpProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pInput    = apvts.getRawParameterValue ("input");
    pGate     = apvts.getRawParameterValue ("gate");
    pGain     = apvts.getRawParameterValue ("gain");
    pBass     = apvts.getRawParameterValue ("bass");
    pMid      = apvts.getRawParameterValue ("mid");
    pTreble   = apvts.getRawParameterValue ("treble");
    pPresence = apvts.getRawParameterValue ("presence");
    pMaster   = apvts.getRawParameterValue ("master");
    pOutput   = apvts.getRawParameterValue ("output");
    pChannel  = apvts.getRawParameterValue ("channel");
    pCab      = apvts.getRawParameterValue ("cab");
}

bool AmpProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const bool inOk  = in  == AudioChannelSet::mono() || in  == AudioChannelSet::stereo();
    const bool outOk = out == AudioChannelSet::mono() || out == AudioChannelSet::stereo();
    return inOk && outOk;
}

void AmpProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    maxBlock = jmax (samplesPerBlock, 128);
    mono.setSize (1, maxBlock);
    dsp.prepare (sr, maxBlock);
    setLatencySamples ((int) std::round (dsp.getLatencySamples()));
}

void AmpProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int total = buffer.getNumSamples();
    if (numIn == 0 || numOut == 0) { buffer.clear(); return; }

    AmpParams p;
    p.inputDb = pInput->load();    p.gateDb = pGate->load();
    p.gain = pGain->load();        p.bass = pBass->load();   p.mid = pMid->load();
    p.treble = pTreble->load();    p.presence = pPresence->load();
    p.master = pMaster->load();    p.outputDb = pOutput->load();
    p.channel = (int) pChannel->load();  p.cab = (int) pCab->load();
    dsp.setParams (p);

    // アンプはモノラル処理：入力を足して1回だけ処理し、全出力chへ書き出す（CPU負荷を最小化）
    for (int pos = 0; pos < total;)
    {
        const int n = jmin (maxBlock, total - pos);
        float* m = mono.getWritePointer (0);
        const float* in0 = buffer.getReadPointer (0) + pos;

        if (numIn >= 2)
        {
            const float* in1 = buffer.getReadPointer (1) + pos;
            for (int i = 0; i < n; ++i) m[i] = 0.5f * (in0[i] + in1[i]);
        }
        else
            FloatVectorOperations::copy (m, in0, n);

        dsp.process (m, n);

        for (int ch = 0; ch < numOut; ++ch)
            FloatVectorOperations::copy (buffer.getWritePointer (ch) + pos, m, n);

        pos += n;
    }
}

void AmpProcessor::loadIR (const File& f)
{
    dsp.loadIR (f);
    irPath = f.getFullPathName();
}

void AmpProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irPath, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void AmpProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            const auto path = vt.getProperty ("irPath").toString();
            if (path.isNotEmpty())
            {
                File f (path);
                if (f.existsAsFile()) loadIR (f);
            }
        }
}

AudioProcessorEditor* AmpProcessor::createEditor() { return new AmpEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AmpProcessor(); }
