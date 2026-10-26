#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "EecLookAndFeel.h"
#include "EecTheme.h"

namespace eec::ui
{
/** Hardware-style push switch: raised face, engraved legend on the left and a
    tally LED. Used for the character bank and for Link. */
class LedButton final : public juce::Button
{
public:
    explicit LedButton (const juce::String& text, juce::Colour tally = col::amber);

    void setAccent (juce::Colour c) { accent = c; repaint(); }
    void setBankItem (bool shouldBeBankItem) { bankItem = shouldBeBankItem; repaint(); }
    void setCaption (const juce::String& text) { setButtonText (text); repaint(); }

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;

private:
    juce::Colour accent;
    bool bankItem = false;
};

/** Vertical peak meter with a slowly falling peak-hold marker. */
class PeakMeter final : public juce::Component
{
public:
    void setLevel (float linearPeak);
    void reset() noexcept { level = 0.0f; hold = 0.0f; holdTicks = 0; }
    void paint (juce::Graphics&) override;

private:
    static float toNorm (float linearPeak) noexcept;   // -60..0 dBFS -> 0..1
    float level = 0.0f;
    float hold = 0.0f;
    int holdTicks = 0;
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
} // namespace eec::ui

