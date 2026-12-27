#include "Editor.h"

#include "../DSP/Character.h"

namespace
{
// Design grid, in design units. Everything is expressed here so the panel can
// be reasoned about (and re-tuned) without touching paint code.
constexpr float kLeft = 32.0f, kRight = 868.0f;
constexpr float kLegendH = 16.0f;

constexpr float kHeaderRuleY = 88.0f, kCaptionY = 100.0f, kBodyY = 120.0f, kBodyH = 232.0f;
constexpr float kBandRuleY = 316.0f, kBandTextY = 322.0f, kBandBarY = 340.0f, kBandBarH = 12.0f;
constexpr float kFooterRuleY = 364.0f, kFooterY = 370.0f;

constexpr float kBankW = 168.0f, kBankH = 40.0f, kBankGap = 8.0f;

// Drive is the hero; Interaction and Output are standard knobs on its axis.
constexpr float kKnobAxisY = 212.0f;
struct KnobPlace { const char* name; float centreX, size; };
constexpr KnobPlace kKnobs[3] = { { "DRIVE", 328.0f, 192.0f },
                                  { "INTERACTION", 524.0f, 144.0f },
                                  { "OUTPUT", 692.0f, 144.0f } };

constexpr float kLoadX = 224.0f, kLoadW = 192.0f;
constexpr float kMapX = 440.0f, kMapW = 328.0f;

constexpr float kChannelKnobX = 524.0f, kChannelKnobY = 48.0f, kChannelKnobSize = 64.0f;
constexpr float kWellX = 564.0f, kWellY = 24.0f, kWellW = 104.0f, kWellH = 48.0f;
constexpr float kLinkX = 692.0f, kLinkW = 176.0f;

constexpr float kMeterW = 32.0f, kMeterX = kRight - kMeterW;
} // namespace

EecEditor::EecEditor (EecProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    setupKnob (drive, eec::params::drive, "Drive", "Saturation into the line amp. Make-up gain is automatic.");
    setupKnob (interaction, eec::params::interaction, "Interaction",
               "How strongly signal load and neighbouring strips affect this one.");
    setupKnob (output, eec::params::output, "Output", "Output trim, -12 to +12 dB.");
    setupKnob (channel, eec::params::channel, "Channel",
               "Console channel 1-72. Fully left is Auto. The number also seeds the component tolerances.");

    for (int i = 0; i < eec::kAvailableCharacters; ++i)
    {
        auto button = std::make_unique<eec::ui::LedButton> (juce::String (eec::characterProfile (i).name),
                                                            eec::ui::col::amber);
        button->onClick = [this, i] { selectCharacter (i); };
        button->setMouseClickGrabsKeyboardFocus (false);
        button->setHasFocusOutline (true);
        addAndMakeVisible (*button);
        characterButtons[(size_t) i] = std::move (button);
    }

    // ButtonAttachment writes the toggle state, so the click has to flip it.
    linkButton.setClickingTogglesState (true);
    linkButton.setMouseClickGrabsKeyboardFocus (false);
    linkButton.setHasFocusOutline (true);
    linkButton.setTooltip ("Connects this instance to the shared console.");
    addAndMakeVisible (linkButton);
    linkAttachment = std::make_unique<ButtonAttachment> (proc.apvts, eec::params::link, linkButton);

    outMeter.setTooltip ("Output peak, dBFS. Click to clear the clip lamp.");
    addAndMakeVisible (outMeter);
    addAndMakeVisible (loadBar);
    consoleMap.setTooltip (EecProcessor::isBus ? "Number of linked channels."
                                               : "This strip (amber) and the two strips that can bleed into it (green).");
    addAndMakeVisible (consoleMap);

    using namespace eec::ui::metrics;
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) designWidth / (double) designHeight);
    setResizeLimits (juce::roundToInt (designWidth * minScale), juce::roundToInt (designHeight * minScale),
                     juce::roundToInt (designWidth * maxScale), juce::roundToInt (designHeight * maxScale));
    setSize ((int) designWidth, (int) designHeight);

    startTimerHz (30);
    timerCallback();
}

EecEditor::~EecEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EecEditor::setupKnob (Knob& k, const char* paramId, const char* title, const char* tooltip)
{
    k.slider.setTitle (title);
    k.slider.setTooltip (tooltip);
    k.slider.setWantsKeyboardFocus (true);
    k.slider.setMouseClickGrabsKeyboardFocus (false);
    k.slider.setHasFocusOutline (true);
    k.slider.setVelocityModeParameters (1.0, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (k.slider);
    k.attachment = std::make_unique<SliderAttachment> (proc.apvts, paramId, k.slider);
}

juce::Rectangle<float> EecEditor::layout (float x, float y, float w, float h) const
{
    return { designOffsetX + x * designScale, designOffsetY + y * designScale,
             w * designScale, h * designScale };
}

juce::Rectangle<float> EecEditor::centredKnob (float centreX, float centreY, float size) const
{
    const float s = size * designScale;
    return { designOffsetX + centreX * designScale - s * 0.5f,
             designOffsetY + centreY * designScale - s * 0.5f, s, s };
}

void EecEditor::drawSilk (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                          float height, juce::Colour colour, juce::Justification justification,
                          float kerning) const
{
    g.setFont (eec::ui::Look::silk (height * designScale, kerning));
    g.setColour (colour);
    g.drawText (text, area, justification, false);
}

void EecEditor::resized()
{
    const float w = (float) getWidth(), h = (float) getHeight();
    designScale = juce::jmin (w / eec::ui::metrics::designWidth, h / eec::ui::metrics::designHeight);
    designOffsetX = (w - eec::ui::metrics::designWidth * designScale) * 0.5f;
    designOffsetY = (h - eec::ui::metrics::designHeight * designScale) * 0.5f;

    for (int i = 0; i < eec::kAvailableCharacters; ++i)
        characterButtons[(size_t) i]->setBounds (
            layout (kLeft, kBodyY + (float) i * (kBankH + kBankGap), kBankW, kBankH).toNearestInt());

    juce::Slider* const sliders[3] = { &drive.slider, &interaction.slider, &output.slider };
    for (int i = 0; i < 3; ++i)
        sliders[i]->setBounds (centredKnob (kKnobs[i].centreX, kKnobAxisY, kKnobs[i].size).toNearestInt());
    channel.slider.setBounds (centredKnob (kChannelKnobX, kChannelKnobY, kChannelKnobSize).toNearestInt());

    linkButton.setBounds (layout (kLinkX, kWellY, kLinkW, kWellH).toNearestInt());
    outMeter.setBounds (layout (kMeterX, kBodyY, kMeterW, kBodyH).toNearestInt());
    loadBar.setBounds (layout (kLoadX, kBandBarY, kLoadW, kBandBarH).toNearestInt());
    consoleMap.setBounds (layout (kMapX, kBandBarY, kMapW, kBandBarH).toNearestInt());

    panelCache = {};
}

void EecEditor::rebuildPanel()
{
    const int w = juce::jmax (1, getWidth()), h = juce::jmax (1, getHeight());
    panelCache = juce::Image (juce::Image::ARGB, w * 2, h * 2, true);
    juce::Graphics g (panelCache);
    g.addTransform (juce::AffineTransform::scale (2.0f));

    using namespace eec::ui;
    const auto left = juce::Justification::centredLeft;
    const auto right = juce::Justification::centredRight;
    const auto centred = juce::Justification::centred;
    const auto plate = layout (8.0f, 8.0f, 884.0f, 384.0f);

    // Matte plate lit from the upper left, like every control on it.
    g.setGradientFill (juce::ColourGradient (col::panel.brighter (0.10f), plate.getTopLeft(),
                                             col::panel.darker (0.25f), plate.getBottomRight(), false));
    g.fillRoundedRectangle (plate, metrics::corner);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), plate.getTopLeft(),
                                             juce::Colours::black.withAlpha (0.50f), plate.getBottomRight(), false));
    g.drawRoundedRectangle (plate.reduced (0.5f), metrics::corner, 1.0f);

    drawSilk (g, "EEC", layout (kLeft, 24.0f, 120.0f, 48.0f), metrics::wordmarkSize, col::cream, left);
    drawSilk (g, EecProcessor::isBus ? "SUMMING BUS" : "CHANNEL STRIP", layout (160.0f, 30.0f, 220.0f, kLegendH),
              metrics::legendSize, col::cream, left);
    drawSilk (g, EEC_DEMO ? "DEMO EDITION" : "ANALOG CONSOLE", layout (160.0f, 50.0f, 220.0f, kLegendH),
              metrics::legendSize, col::creamDim, left);

    drawSilk (g, "CHANNEL", layout (384.0f, 30.0f, 96.0f, kLegendH), metrics::legendSize, col::creamDim, right);
    Look::drawWell (g, layout (kWellX, kWellY, kWellW, kWellH), metrics::corner);

    g.setColour (col::hair);
    for (float y : { kHeaderRuleY, kFooterRuleY })
        g.fillRect (layout (kLeft, y, kRight - kLeft, 1.0f));
    g.fillRect (layout (kLoadX, kBandRuleY, kMapX + kMapW - kLoadX, 1.0f));

    drawSilk (g, "CHARACTER", layout (kLeft, kCaptionY, kBankW, kLegendH), metrics::legendSize, col::creamDim, left);
    for (const auto& k : kKnobs)
        drawSilk (g, k.name, layout (k.centreX - 80.0f, kKnobAxisY - k.size * 0.5f - kLegendH, 160.0f, kLegendH),
                  metrics::legendSize, col::creamDim, centred);
    drawSilk (g, "OUT dBFS", layout (kRight - 96.0f, kCaptionY, 96.0f, kLegendH), metrics::legendSize, col::creamDim, right);

    // Meter scale, printed in the gutter so the bar itself stays clean.
    const float barH = kBodyH * (1.0f - PeakMeter::lampShare);
    for (int db : { 0, -6, -12, -24, -36, -48 })
    {
        const float y = kBodyY + kBodyH - barH * (float) (db + 60) / 60.0f;
        drawSilk (g, juce::String (db), layout (kMeterX - 52.0f, y - kLegendH * 0.5f, 40.0f, kLegendH),
                  metrics::legendSize, col::creamDim, right, 0.02f);
        g.setColour (col::hair);
        g.fillRect (layout (kMeterX - 8.0f, y - 0.5f, 4.0f, 1.0f));
    }

    drawSilk (g, "CONSOLE LOAD", layout (kLoadX, kBandTextY, kLoadW, kLegendH), metrics::legendSize, col::creamDim, left);
    drawSilk (g, EecProcessor::isBus ? "CHANNELS" : "POSITION", layout (kMapX, kBandTextY, kMapW, kLegendH),
              metrics::legendSize, col::creamDim, left);

    drawSilk (g, "SHIFT: FINE    DOUBLE-CLICK: DEFAULT", layout (250.0f, kFooterY, 400.0f, kLegendH),
              metrics::legendSize, col::creamDim, centred);
    drawSilk (g, "EON AUDIO", layout (kRight - 200.0f, kFooterY, 200.0f, kLegendH), metrics::legendSize, col::creamDim, right);
}

void EecEditor::paint (juce::Graphics& g)
{
    using namespace eec::ui;
    const auto left = juce::Justification::centredLeft;
    const auto right = juce::Justification::centredRight;
    const auto centred = juce::Justification::centred;

    g.fillAll (col::desk);
    if (panelCache.isNull())
        rebuildPanel();
    g.drawImage (panelCache, getLocalBounds().toFloat());

    // Knob values sit in the open bottom of each tick ring.
    const juce::String* const values[3] = { &driveValue, &interactionValue, &outputValue };
    const juce::Slider* const sliders[3] = { &drive.slider, &interaction.slider, &output.slider };
    for (int i = 0; i < 3; ++i)
        drawSilk (g, *values[i], layout (kKnobs[i].centreX - 80.0f, kKnobAxisY + kKnobs[i].size * 0.35f + 6.0f, 160.0f, 24.0f),
                  metrics::valueSize, sliders[i] == activeKnob ? col::amber : col::cream, centred, 0.04f);

    drawSilk (g, channelMode, layout (384.0f, 50.0f, 96.0f, kLegendH), metrics::legendSize, col::cream, right);
    drawSilk (g, channelValue, layout (kWellX, kWellY, kWellW, kWellH), metrics::numberSize, col::amber, centred);
    drawSilk (g, loadValue, layout (kLoadX, kBandTextY, kLoadW, kLegendH), metrics::legendSize, col::cream, right);
    drawSilk (g, consoleValue, layout (kMapX, kBandTextY, kMapW, kLegendH), metrics::legendSize, col::cream, right);
    drawSilk (g, latencyValue, layout (kLeft, kFooterY, 220.0f, kLegendH), metrics::legendSize, col::creamDim, left);
}

void EecEditor::setText (juce::String& target, const juce::String& next)
{
    if (target != next)
    {
        target = next;
        repaint();
    }
}

void EecEditor::selectCharacter (int index)
{
    if (auto* param = proc.apvts.getParameter (eec::params::character))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost ((float) index / (float) juce::jmax (1, eec::kAvailableCharacters - 1));
        param->endChangeGesture();
    }
}

void EecEditor::timerCallback()
{
    const int character = juce::jlimit (0, eec::kAvailableCharacters - 1,
                                       (int) std::lround (proc.apvts.getRawParameterValue (eec::params::character)->load()));
    for (int i = 0; i < eec::kAvailableCharacters; ++i)
        characterButtons[(size_t) i]->setToggleState (i == character, juce::dontSendNotification);

    const juce::Slider* nowActive = nullptr;
    for (const auto* k : { &drive, &interaction, &output })
        if (k->slider.isMouseOverOrDragging())
            nowActive = &k->slider;
    if (nowActive != activeKnob)
    {
        activeKnob = nowActive;
        repaint();
    }

    const auto& prof = eec::characterProfile (character);
    const double driveDb = (double) proc.apvts.getRawParameterValue (eec::params::drive)->load() / 10.0 * prof.driveDbMax;

    juce::String nextDrive;
    nextDrive << juce::String (driveDb, 1) << " dB";
    setText (driveValue, nextDrive);

    juce::String nextInteraction;
    nextInteraction << (int) std::lround (proc.apvts.getRawParameterValue (eec::params::interaction)->load()) << " %";
    setText (interactionValue, nextInteraction);

    // Rounded first, so a tiny negative value does not print as "-0.0".
    const double outDb = std::round ((double) proc.apvts.getRawParameterValue (eec::params::output)->load() * 10.0) / 10.0 + 0.0;
    juce::String nextOutput;
    nextOutput << (outDb > 0.0 ? "+" : "") << juce::String (outDb, 1) << " dB";
    setText (outputValue, nextOutput);

    const int manual = (int) std::lround (proc.apvts.getRawParameterValue (eec::params::channel)->load());
    const int resolved = proc.getResolvedChannel();
    setText (channelValue, juce::String (resolved).paddedLeft ('0', 2));
    setText (channelMode, manual > 0 ? "MANUAL" : "AUTO");

    // The link state comes from the audio callback, so a stopped host reads IDLE.
    const bool linkOn = proc.apvts.getRawParameterValue (eec::params::link)->load() > 0.5f;
    const bool active = linkOn && proc.isLinkActive();
    const float load = active ? proc.getConsoleLoad() : 0.0f;
    setText (loadValue, active ? juce::String (juce::roundToInt (load * 100.0f)) + " %" : juce::String ("-"));

    juce::String nextConsole (linkOn ? "LINK IDLE" : "LINK OFF");
    if (active)
    {
        nextConsole = juce::String (proc.getLiveChannelCount()) + " LINKED";
        if (! EecProcessor::isBus)
            nextConsole << " / " << proc.getLeakContributors() << " ADJACENT";
    }
    setText (consoleValue, nextConsole);

    if (EecProcessor::isBus)
        consoleMap.showCount (active ? proc.getLiveChannelCount() : 0);
    else
        consoleMap.showPosition (resolved, active);

    juce::String nextLatency;
    nextLatency << "LATENCY " << proc.getLatencySamples() << " SAMPLES";
    setText (latencyValue, nextLatency);

    outMeter.setLevel (proc.takeOutputPeak());
    loadBar.setValue (load);
}
