#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "EecLookAndFeel.h"
#include "EecTheme.h"

namespace eec::ui
{
/** Hardware-style push switch: raised face, tally LED on the left and an
    engraved legend. Used for the character bank and for Link. */
class LedButton final : public juce::Button
{
public:
    explicit LedButton (const juce::String& text, juce::Colour tally = col::amber);

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;

private:
    juce::Colour accent;
};

/** Vertical peak meter with a slowly falling peak-hold marker and a clip lamp
    that stays lit until the meter is clicked. */
class PeakMeter final : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    // Share of the height taken by the clip lamp; the scale printed next to the
    // meter needs it to line up with the bar.
    static constexpr float lampShare = 0.06f;

    void setLevel (float linearPeak);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { clipped = false; repaint(); }

private:
    static float toNorm (float linearPeak) noexcept;   // -60..0 dBFS -> 0..1
    float level = 0.0f;
    float hold = 0.0f;
    int holdTicks = 0;
    bool clipped = false;
};

/** Segmented LED bar, as printed on a console's status strip. */
class LedBar final : public juce::Component
{
public:
    void setValue (float value01);
    void paint (juce::Graphics&) override;

private:
    static constexpr int segments = 14;
    float value = 0.0f;
};
/** The whole console as one row of strips. A channel shows where it sits and
    which two strips can bleed into it; the bus shows how many are linked. */
class ConsoleMap final : public juce::Component,
                         public juce::SettableTooltipClient
{
public:
    explicit ConsoleMap (int numStrips) : strips (numStrips) {}

    void showPosition (int ownChannel, bool isLinked) { set (ownChannel, isLinked, 0); }
    void showCount (int linkedChannels)                { set (0, true, linkedChannels); }
    void paint (juce::Graphics&) override;

private:
    void set (int newChannel, bool nowLinked, int newCount);
    const int strips;
    int channel = 0, count = 0;
    bool linked = false;
};
} // namespace eec::ui

