#include "PluginEditor.h"

using namespace juce;

AmpEditor::AmpEditor (AmpProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    static const char* ids[]   = { "input", "gate", "gain", "bass", "mid", "treble", "presence", "master", "output" };
    static const char* names[] = { "INPUT", "GATE", "GAIN", "BASS", "MID", "TREBLE", "PRESENCE", "MASTER", "OUTPUT" };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 64, 18);
        k.slider.setColour (Slider::rotarySliderFillColourId, Colour (0xffff9a2e));
        k.slider.setColour (Slider::thumbColourId, Colours::white);
        k.slider.setColour (Slider::textBoxTextColourId, Colours::white);
        k.slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        k.label.setText (names[i], dontSendNotification);
        k.label.setJustificationType (Justification::centred);
        k.label.setFont (FontOptions (13.0f, Font::bold));
        k.label.setColour (Label::textColourId, Colour (0xffd8d8d8));
        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.label);
        k.attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
    }
    knobs[1].slider.setTextValueSuffix (" dB");   // gate
    knobs[0].slider.setTextValueSuffix (" dB");
    knobs[8].slider.setTextValueSuffix (" dB");

    channelBox.addItemList ({ "Clean", "Crunch", "Lead" }, 1);
    cabBox.addItemList ({ "Cab Off", "Cab Built-in", "Cab IR" }, 1);
    addAndMakeVisible (channelBox);
    addAndMakeVisible (cabBox);
    channelAttach = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "channel", channelBox);
    cabAttach     = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "cab", cabBox);

    irLabel.setText (proc.getIRName().isEmpty() ? "(no IR loaded)" : proc.getIRName(), dontSendNotification);
    irLabel.setColour (Label::textColourId, Colour (0xff9a9a9a));
    addAndMakeVisible (irLabel);

    irButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Select a cabinet IR (wav/aiff)", File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [this] (const FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (! f.existsAsFile()) return;
                proc.loadIR (f);
                irLabel.setText (f.getFileName(), dontSendNotification);
                if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter ("cab")))
                    *prm = 2;
            });
    };
    addAndMakeVisible (irButton);

    setSize (860, 330);
}

void AmpEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff2a2a2e), 0.f, 0.f, Colour (0xff111113), 0.f, (float) getHeight(), false));
    g.fillAll();
    g.setColour (Colour (0xffff9a2e));
    g.setFont (FontOptions (26.0f, Font::bold));
    g.drawText ("LITE AMP", 20, 8, 200, 36, Justification::centredLeft);
    g.setColour (Colour (0xff777777));
    g.setFont (FontOptions (12.0f));
    g.drawText ("2x oversampled / mono / low CPU", getWidth() - 270, 8, 250, 36, Justification::centredRight);
}

void AmpEditor::resized()
{
    auto r = getLocalBounds().reduced (16);
    r.removeFromTop (40);

    auto top = r.removeFromTop (30);
    channelBox.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (10);
    cabBox.setBounds (top.removeFromLeft (140));
    top.removeFromLeft (10);
    irButton.setBounds (top.removeFromLeft (100));
    top.removeFromLeft (10);
    irLabel.setBounds (top);

    r.removeFromTop (16);
    const int w = r.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto c = r.removeFromLeft (w);
        k.label.setBounds (c.removeFromTop (20));
        k.slider.setBounds (c);
    }
}
