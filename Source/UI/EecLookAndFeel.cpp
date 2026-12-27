#include "EecLookAndFeel.h"

namespace eec::ui
{
Look::Look()
{
    setColourScheme (juce::LookAndFeel_V4::getDarkColourScheme());
    setColour (juce::Label::textColourId, col::creamDim);
    setColour (juce::Slider::rotarySliderFillColourId, col::amber);
    setColour (juce::Slider::rotarySliderOutlineColourId, col::hair);
    setColour (juce::Slider::textBoxTextColourId, col::cream);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::PopupMenu::backgroundColourId, col::panelHi);
    setColour (juce::PopupMenu::textColourId, col::cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::amber.withAlpha (0.30f));
    setColour (juce::TooltipWindow::backgroundColourId, col::panelHi);
    setColour (juce::TooltipWindow::textColourId, col::cream);
}

juce::Font Look::silk (float height, float kerning)
{
    juce::Font f { juce::FontOptions (height, juce::Font::bold) };
    f.setExtraKerningFactor (kerning);
    return f;
}

void Look::drawRaisedFace (juce::Graphics& g, juce::Rectangle<float> r, float corner, bool pressed)
{
    // Light comes from the upper left on every surface, so the gradient and the
    // edge highlight both run along that diagonal.
    juce::ColourGradient grad (pressed ? col::groove : col::panelHi.brighter (0.10f), r.getTopLeft(),
                               pressed ? col::panelHi.darker (0.30f) : col::panel.brighter (0.02f),
                               r.getBottomRight(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);

    juce::ColourGradient edge (pressed ? juce::Colours::black.withAlpha (0.60f) : juce::Colours::white.withAlpha (0.16f),
                               r.getTopLeft(),
                               pressed ? juce::Colours::white.withAlpha (0.08f) : juce::Colours::black.withAlpha (0.45f),
                               r.getBottomRight(), false);
    g.setGradientFill (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void Look::drawWell (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (col::groove);
    g.fillRoundedRectangle (r, corner);
    juce::ColourGradient edge (juce::Colours::black, r.getTopLeft(),
                               juce::Colours::white.withAlpha (0.14f), r.getBottomRight(), false);
    g.setGradientFill (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void Look::drawTickRing (juce::Graphics& g, juce::Point<float> centre, float radius, int ticks) const
{
    constexpr float startAngle = juce::MathConstants<float>::pi * 1.25f;   // 225 deg
    constexpr float endAngle   = juce::MathConstants<float>::pi * 2.75f;   // 495 deg

    for (int i = 0; i < ticks; ++i)
    {
        const float t = ticks > 1 ? (float) i / (float) (ticks - 1) : 0.0f;
        const float angle = startAngle + t * (endAngle - startAngle);
        const bool major = (i % 5) == 0;
        const float inner = radius * (major ? 0.88f : 0.93f);
        const juce::Point<float> dir { std::sin (angle), -std::cos (angle) };
        g.setColour (major ? col::cream : col::creamDim);
        g.drawLine ({ centre + dir * inner, centre + dir * radius }, major ? 2.0f : 1.4f);
    }
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                             float pos, float rotaryStartAngle, float rotaryEndAngle,
                             juce::Slider& slider)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (1.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto centre = area.getCentre();
    const float angle = rotaryStartAngle + juce::jlimit (0.0f, 1.0f, pos) * (rotaryEndAngle - rotaryStartAngle);

    const bool active = slider.isMouseOverOrDragging();

    drawTickRing (g, centre, radius * 0.97f, 11);

    // Value arc sits just inside the tick ring.
    const float arcRadius = radius * 0.86f;
    juce::Path arc;
    // Bipolar ranges (Output) read from 0 dB at twelve o'clock, not from the end stop.
    const float arcOrigin = slider.getMinimum() < 0.0 ? 0.5f * (rotaryStartAngle + rotaryEndAngle)
                                                      : rotaryStartAngle;
    arc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, arcOrigin, angle, true);
    g.setColour (active ? col::amber.brighter (0.25f) : col::amber);
    g.strokePath (arc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));

    const float bodyR = radius * 0.70f;
    // Dark halo first: the cap has to separate from a graphite plate even at
    // small sizes.
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (centre.x - bodyR - 1.0f, centre.y - bodyR - 1.0f,
                   (bodyR + 3.0f) * 2.0f, (bodyR + 3.0f) * 2.0f);

    // Turned cap: one light from the upper left, consistent on every knob.
    juce::ColourGradient body (col::panelHi.brighter (active ? 0.50f : 0.34f),
                               centre.translated (-bodyR * 0.45f, -bodyR * 0.55f),
                               col::groove.brighter (0.16f),
                               centre.translated (bodyR * 0.55f, bodyR * 0.65f), true);
    g.setGradientFill (body);
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.2f);

    // Machined step: the inner circle every console knob has.
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawEllipse (centre.x - bodyR * 0.56f, centre.y - bodyR * 0.56f,
                   bodyR * 1.12f, bodyR * 1.12f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (centre.x - bodyR * 0.50f, centre.y - bodyR * 0.50f,
                   bodyR * 1.00f, bodyR * 1.00f, 1.0f);

    juce::Path rim;
    rim.addCentredArc (centre.x, centre.y, bodyR - 1.0f, bodyR - 1.0f, 0.0f,
                       juce::MathConstants<float>::pi * 1.35f,
                       juce::MathConstants<float>::pi * 2.15f, true);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.strokePath (rim, juce::PathStrokeType (1.4f));

    const juce::Point<float> dir { std::sin (angle), -std::cos (angle) };
    const auto pointerStart = centre + dir * (bodyR * 0.22f);
    const auto pointerEnd   = centre + dir * (bodyR * 0.96f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawLine ({ pointerStart.translated (0.8f, 0.9f), pointerEnd.translated (0.8f, 0.9f) }, 3.8f);
    g.setColour (col::cream);
    g.drawLine ({ pointerStart, pointerEnd }, 3.0f);
    g.setColour (col::cream.withAlpha (0.9f));
    g.fillEllipse (centre.x - 2.0f, centre.y - 2.0f, 4.0f, 4.0f);
}

juce::Font Look::getLabelFont (juce::Label&)
{
    return silk (metrics::legendSize, 0.10f);
}

juce::Font Look::getPopupMenuFont()
{
    return juce::Font { juce::FontOptions (metrics::legendSize) };
}
} // namespace eec::ui

