#include "Controls.h"

namespace eec::ui
{
LedButton::LedButton (const juce::String& text, juce::Colour tally)
    : juce::Button (text), accent (tally)
{
}

void LedButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    const float corner = bankItem ? 2.0f : 3.0f;

    Look::drawRaisedFace (g, r, corner, down || on);

    if (on)
    {
        g.setColour (accent.withAlpha (0.10f));
        g.fillRoundedRectangle (r.reduced (1.0f), corner);
        g.setColour (accent.withAlpha (0.55f));
        g.drawRoundedRectangle (r.reduced (0.75f), corner, 1.0f);
    }
    else if (highlighted)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (r.reduced (1.0f), corner);
    }

    // Tally LED on the left, legend to its right.
    const float ledR = juce::jlimit (2.0f, 3.4f, r.getHeight() * 0.11f);
    const juce::Point<float> led { r.getX() + ledR + 7.0f, r.getCentreY() };
    if (on)
    {
        g.setColour (accent.withAlpha (0.22f));
        g.fillEllipse (led.x - ledR * 2.1f, led.y - ledR * 2.1f, ledR * 4.2f, ledR * 4.2f);
    }
    g.setColour (on ? accent : juce::Colour (0xff2a2e33));
    g.fillEllipse (led.x - ledR, led.y - ledR, ledR * 2.0f, ledR * 2.0f);

    auto textArea = r.withTrimmedLeft (ledR * 2.0f + 14.0f).withTrimmedRight (4.0f);
    g.setFont (Look::silk (juce::jlimit (8.0f, 11.0f, r.getHeight() * 0.34f), 0.16f));
    g.setColour (on ? accent : col::creamDim);
    g.drawText (getButtonText(), textArea.toNearestInt(), juce::Justification::centredLeft);
}

float PeakMeter::toNorm (float linearPeak) noexcept
{
    if (linearPeak <= 1.0e-6f)
        return 0.0f;
    const float db = juce::jlimit (-60.0f, 0.0f, 20.0f * std::log10 (linearPeak));
    return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
}

void PeakMeter::setLevel (float linearPeak)
{
    const float norm = toNorm (linearPeak);
    level = norm > level ? norm : level * 0.86f;
    if (norm >= hold)
    {
        hold = norm;
        holdTicks = 45;
    }
    else if (--holdTicks <= 0)
    {
        hold = juce::jmax (level, hold - 0.012f);
    }
    repaint();
}

void PeakMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Look::drawWell (g, r, 2.0f);
    auto bar = r.reduced (2.0f);

    juce::ColourGradient grad (col::green, bar.getBottomLeft(),
                               col::red, bar.getTopLeft(), false);
    grad.addColour (0.55, col::green);
    grad.addColour (0.80, col::amber);

    const float litH = bar.getHeight() * level;
    if (litH > 0.5f)
    {
        auto lit = bar.withTop (bar.getBottom() - litH);
        g.saveState();
        g.reduceClipRegion (lit.toNearestInt());
        g.setGradientFill (grad);
        g.fillRect (bar);
        g.restoreState();
    }

    if (hold > 0.01f)
    {
        const float holdY = bar.getBottom() - bar.getHeight() * hold;
        g.setColour (col::cream.withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (bar.getX(), holdY - 0.5f, bar.getWidth(), 1.2f));
    }

    // Printed dB ticks on the left edge.
    g.setColour (col::creamFaint.withAlpha (0.7f));
    for (int db : { -48, -36, -24, -12, -6 })
    {
        const float t = (float) (db + 60) / 60.0f;
        const float y = bar.getBottom() - bar.getHeight() * t;
        g.drawLine (bar.getX(), y, bar.getX() + 2.5f, y, 1.0f);
    }
}

void LedBar::setValue (float value01)
{
    const float v = juce::jlimit (0.0f, 1.0f, value01);
    if (std::abs (v - value) > 0.004f)
    {
        value = v;
        repaint();
    }
}

void LedBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Look::drawWell (g, r.reduced (0.5f), 2.0f);

    const float gap = 2.0f;
    const float segW = (r.getWidth() - gap * (float) (segments + 1)) / (float) segments;
    const int lit = (int) std::round (value * (float) segments);

    for (int i = 0; i < segments; ++i)
    {
        auto seg = juce::Rectangle<float> (r.getX() + gap + (float) i * (segW + gap),
                                           r.getY() + gap, segW, r.getHeight() - gap * 2.0f);
        const bool on = i < lit;
        juce::Colour c = i >= segments - 2 ? col::red : (i >= segments - 5 ? col::amber : col::green);
        g.setColour (on ? c : col::groove.brighter (0.12f));
        g.fillRoundedRectangle (seg, 1.0f);
    }
}
} // namespace eec::ui

