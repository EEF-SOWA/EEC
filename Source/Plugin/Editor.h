#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Processor.h"

// Minimal functional editor (Phase 6 replaces the look, not the controls).
class EecEditor final : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit EecEditor (EecProcessor&);
    ~EecEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    void setupKnob (Knob&, const char* paramId, const juce::String& title);

    EecProcessor& proc;
    Knob drive, interaction, output, channel;
    juce::ComboBox character;
    juce::Label characterLabel;
    juce::ToggleButton linkButton { "Link" };
    juce::Label status;
    std::unique_ptr<ComboAttachment> characterAttachment;
    std::unique_ptr<ButtonAttachment> linkAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EecEditor)
};
