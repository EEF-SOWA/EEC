#pragma once
#include <array>
#include <juce_audio_utils/juce_audio_utils.h>

#include "Processor.h"
#include "../UI/Controls.h"
#include "../UI/EecLookAndFeel.h"

/** Console-faceplate editor: character bank, a large Drive knob with two
    standard knobs, a map of the shared console and a full-height output meter. The whole surface is
    drawn from one design grid (900x400 units) so the faceplate scales as a
    single piece instead of reflowing. */
class EecEditor final : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit EecEditor (EecProcessor&);
    ~EecEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<SliderAttachment> attachment;
    };

    void setupKnob (Knob&, const char* paramId, const char* title, const char* tooltip);
    void setText (juce::String& target, const juce::String& next);
    void timerCallback() override;
    void selectCharacter (int index);
    void rebuildPanel();
    void drawSilk (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area,
                   float height, juce::Colour colour,
                   juce::Justification justification = juce::Justification::centredLeft,
                   float kerning = 0.10f) const;

    juce::Rectangle<float> layout (float x, float y, float w, float h) const;
    juce::Rectangle<float> centredKnob (float centreX, float centreY, float size) const;
    float designScale = 1.0f, designOffsetX = 0.0f, designOffsetY = 0.0f;

    EecProcessor& proc;
    eec::ui::Look look;

    Knob drive, interaction, output, channel;
    std::array<std::unique_ptr<eec::ui::LedButton>, eec::kNumCharacters> characterButtons;
    eec::ui::LedButton linkButton { "LINK", eec::ui::col::green };
    eec::ui::PeakMeter outMeter;
    eec::ui::LedBar loadBar;
    eec::ui::ConsoleMap consoleMap { eec::link::kMaxChannelNumber };
    juce::TooltipWindow tooltips { this, 700 };
    const juce::Slider* activeKnob = nullptr;
    std::unique_ptr<ButtonAttachment> linkAttachment;

    juce::Image panelCache;

    juce::String driveValue, interactionValue, outputValue, channelValue;
    juce::String loadValue, consoleValue, channelMode, latencyValue;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EecEditor)
};
