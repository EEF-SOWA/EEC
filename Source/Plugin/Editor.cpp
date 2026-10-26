#include "Editor.h"

EecEditor::EecEditor (EecProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setupKnob (drive, eec::params::drive, "Drive");
    setupKnob (interaction, eec::params::interaction, "Interaction");
    setupKnob (output, eec::params::output, "Output");
    setupKnob (channel, eec::params::channel, "Channel");

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (eec::params::character)))
        character.addItemList (choice->choices, 1);
    addAndMakeVisible (character);
    characterAttachment = std::make_unique<ComboAttachment> (proc.apvts, eec::params::character, character);
    characterLabel.setText ("Character", juce::dontSendNotification);
    characterLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (characterLabel);

    addAndMakeVisible (linkButton);
    linkAttachment = std::make_unique<ButtonAttachment> (proc.apvts, eec::params::link, linkButton);

    status.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (status);

    setSize (560, 280);
    startTimerHz (4);
    timerCallback();
}

EecEditor::~EecEditor()
{
    stopTimer();
}

void EecEditor::setupKnob (Knob& k, const char* paramId, const juce::String& title)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    addAndMakeVisible (k.slider);
    k.attachment = std::make_unique<SliderAttachment> (proc.apvts, paramId, k.slider);
    k.label.setText (title, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.label);
}

void EecEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1d1f22));
    g.setColour (juce::Colour (0xffd8c9a3));
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText (EecProcessor::isBus ? "EEC BUS" : "EEC", 16, 8, 200, 28, juce::Justification::centredLeft);
#if EEC_DEMO
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("DEMO", getWidth() - 80, 8, 64, 28, juce::Justification::centredRight);
#endif
}

void EecEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (32);
    auto bottom = area.removeFromBottom (28);
    status.setBounds (bottom.removeFromLeft (bottom.getWidth() - 90));
    linkButton.setBounds (bottom);

    const int w = area.getWidth() / 5;
    auto place = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds (r.removeFromTop (20));
        k.slider.setBounds (r);
    };
    place (drive, area.removeFromLeft (w));
    auto charArea = area.removeFromLeft (w);
    characterLabel.setBounds (charArea.removeFromTop (20));
    character.setBounds (charArea.withSizeKeepingCentre (w - 8, 26));
    place (interaction, area.removeFromLeft (w));
    place (output, area.removeFromLeft (w));
    place (channel, area);
}

void EecEditor::timerCallback()
{
    juce::String s;
    s << (EecProcessor::isBus ? "Bus unit " : "Console channel ") << proc.getResolvedChannel();
    if (proc.isLinkActive())
    {
        s << "  |  linked: " << proc.getLiveChannelCount() << " channel(s)"
          << (proc.isCrossProcess() ? "" : " (this process only)");
        if (! EecProcessor::isBus)
            s << "  |  crosstalk: " << proc.getLeakContributors();
    }
    else
        s << "  |  link off";
    status.setText (s, juce::dontSendNotification);
}
