#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "EecTheme.h"

namespace eec::ui
{
/** Console-faceplate look: matte panel, black plastic knobs with a cream
    pointer and an engraved tick ring, LED tallies instead of glossy buttons. */
class Look final : public juce::LookAndFeel_V4
{
public:
    Look();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    /** Tick ring printed around a knob; the 0/50/100 positions are longer. */
    void drawTickRing (juce::Graphics&, juce::Point<float> centre, float radius, int ticks) const;

    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getPopupMenuFont() override;

    /** Silk-screen type: heavy, tightly kerned, all caps at the call site. */
    static juce::Font silk (float height, float kerning = 0.14f);

    /** Raised control face with a light top edge and a dark bottom shadow. */
    static void drawRaisedFace (juce::Graphics&, juce::Rectangle<float>, float corner, bool pressed);

    /** Inset well (grooves, readouts). */
    static void drawWell (juce::Graphics&, juce::Rectangle<float>, float corner);
};
} // namespace eec::ui

