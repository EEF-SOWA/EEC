#include "Editor.h"

#include "../DSP/Character.h"

namespace
{
// Design grid, in design units. Everything is expressed here so the panel can
// be reasoned about (and re-tuned) without touching paint code.
constexpr float kBankX = 30.0f, kBankY = 116.0f, kBankW = 176.0f;
constexpr float kBankH = 44.0f, kBankGap = 7.0f;
constexpr float kKnobColX[3] = { 220.0f, 402.0f, 584.0f };
constexpr float kKnobColW = 174.0f;
constexpr float kKnobTop = 116.0f, kKnobSize = 168.0f;

constexpr float kWellX = 568.0f, kWellY = 18.0f, kWellW = 140.0f, kWellH = 48.0f;
constexpr float kChannelKnobCentreX = 520.0f, kChannelKnobCentreY = 46.0f;
constexpr float kChannelKnobSize = 64.0f;

constexpr float kMeterX = 812.0f, kMeterY = 116.0f, kMeterW = 34.0f, kMeterH = 244.0f;

constexpr float kKnobCentreY = kKnobTop + kKnobSize * 0.5f;
} // namespace

EecEditor::EecEditor (EecProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    setupKnob (drive, eec::params::drive, eec::ui::col::red, 3.0);
    setupKnob (interaction, eec::params::interaction, eec::ui::col::blue, 50.0);
    setupKnob (output, eec::params::output, eec::ui::col::amber, 0.0);
    setupKnob (channel, eec::params::channel, eec::ui::col::creamDim, 0.0);

    for (int i = 0; i < eec::kAvailableCharacters; ++i)
    {
        auto button = std::make_unique<eec::ui::LedButton> (juce::String (eec::characterProfile (i).name),
                                                            eec::ui::col::amber);
        button->setBankItem (true);
        button->setClickingTogglesState (false);
        button->onClick = [this, i] { selectCharacter (i); };
        addAndMakeVisible (*button);
        characterButtons[(size_t) i] = std::move (button);
    }

    linkButton.setClickingTogglesState (false);
    addAndMakeVisible (linkButton);
    linkAttachment = std::make_unique<ButtonAttachment> (proc.apvts, eec::params::link, linkButton);

    addAndMakeVisible (outMeter);
    addAndMakeVisible (loadBar);

    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) eec::ui::metrics::designWidth / (double) eec::ui::metrics::designHeight);
    setResizeLimits (720, 320, 1350, 600);
    setSize ((int) eec::ui::metrics::designWidth, (int) eec::ui::metrics::designHeight);

    startTimerHz (30);
    timerCallback();
}

EecEditor::~EecEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EecEditor::setupKnob (Knob& k, const char* paramId, juce::Colour accent, double defaultValue)
{
    k.slider.getProperties().set ("accent", (int) accent.getARGB());
    k.slider.setDoubleClickReturnValue (true, defaultValue);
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
    g.setFont (eec::ui::Look::silk (juce::jmax (7.0f, height * designScale), kerning));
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
        if (characterButtons[(size_t) i] != nullptr)
            characterButtons[(size_t) i]->setBounds (
                layout (kBankX, kBankY + (float) i * (kBankH + kBankGap), kBankW, kBankH).toNearestInt());

    linkButton.setBounds (layout (730.0f, 26.0f, 146.0f, 42.0f).toNearestInt());

    drive.slider.setBounds (centredKnob (kKnobColX[0] + kKnobColW * 0.5f, kKnobCentreY, kKnobSize).toNearestInt());
    interaction.slider.setBounds (centredKnob (kKnobColX[1] + kKnobColW * 0.5f, kKnobCentreY, kKnobSize).toNearestInt());
    output.slider.setBounds (centredKnob (kKnobColX[2] + kKnobColW * 0.5f, kKnobCentreY, kKnobSize).toNearestInt());
    channel.slider.setBounds (centredKnob (kChannelKnobCentreX, kChannelKnobCentreY, kChannelKnobSize).toNearestInt());

    outMeter.setBounds (layout (kMeterX, kMeterY, kMeterW, kMeterH).toNearestInt());
    loadBar.setBounds (layout (220.0f, 326.0f, 144.0f, 16.0f).toNearestInt());

    panelCache = {};
}

void EecEditor::rebuildPanel()
{
    const int w = juce::jmax (1, getWidth()), h = juce::jmax (1, getHeight());
    panelCache = juce::Image (juce::Image::ARGB, w * 2, h * 2, true);
    juce::Graphics g (panelCache);
    g.addTransform (juce::AffineTransform::scale (2.0f));

    const auto plate = layout (8.0f, 8.0f, 884.0f, 384.0f);

    // Matte plate: one soft vertical gradient, a light top edge and a dark
    // inner border. No texture: this is painted metal, not paper.
    juce::ColourGradient plateGrad (eec::ui::col::panel.brighter (0.06f), plate.getTopLeft(),
                                     eec::ui::col::panel.darker (0.22f), plate.getBottomLeft(), false);
    g.setGradientFill (plateGrad);
    g.fillRoundedRectangle (plate, eec::ui::metrics::corner);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (plate.reduced (0.5f), eec::ui::metrics::corner, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (plate.reduced (1.5f), eec::ui::metrics::corner, 1.0f);

    // Wordmark block: name, model line, revision, then the one-line promise.
    drawSilk (g, "EEC", layout (30.0f, 6.0f, 90.0f, 46.0f), 34.0f, eec::ui::col::cream,
              juce::Justification::centredLeft, 0.24f);
#if EEC_DEMO
    drawSilk (g, "DEMO", layout (112.0f, 24.0f, 60.0f, 14.0f), 10.0f, eec::ui::col::red,
              juce::Justification::centredLeft, 0.18f);
#endif
    drawSilk (g, EecProcessor::isBus ? "SUMMING BUS" : "CHANNEL STRIP", layout (170.0f, 12.0f, 290.0f, 15.0f),
              11.0f, eec::ui::col::creamDim, juce::Justification::centredLeft, 0.22f);
    drawSilk (g, EecProcessor::isBus ? "E-SERIES - REV 2 - 8 CHANNELS" : "E-SERIES - REV 2 - 72 CHANNELS",
              layout (170.0f, 30.0f, 290.0f, 12.0f), 9.0f, eec::ui::col::creamFaint,
              juce::Justification::centredLeft, 0.20f);
    drawSilk (g, EecProcessor::isBus ? "SHARED CONSOLE LOAD - TRANSFORMER OUTPUT"
                                     : "TRANSFORMER COLOUR - SHARED LOAD - CROSSTALK",
              layout (30.0f, 54.0f, 420.0f, 14.0f), 10.0f, eec::ui::col::creamDim,
              juce::Justification::centredLeft, 0.16f);

    // Channel readout well (number is painted live).
    eec::ui::Look::drawWell (g, layout (kWellX, kWellY, kWellW, kWellH), 4.0f);
    drawSilk (g, "CHANNEL", layout (kWellX, kWellY + kWellH + 3.0f, kWellW, 10.0f), 8.5f,
              eec::ui::col::creamDim, juce::Justification::centred, 0.22f);
    drawSilk (g, "CH SET", layout (kChannelKnobCentreX - 32.0f, 80.0f, 64.0f, 10.0f), 8.5f,
              eec::ui::col::creamFaint, juce::Justification::centred, 0.22f);

    // Header rule with the single red brand segment.
    const float ruleY = layout (0.0f, 96.0f, 0.0f, 0.0f).getY();
    g.setColour (eec::ui::col::hair);
    g.drawLine (layout (30.0f, 0.0f, 0.0f, 0.0f).getX(), ruleY,
                layout (870.0f, 0.0f, 0.0f, 0.0f).getX(), ruleY, 1.0f);
    g.setColour (eec::ui::col::red);
    g.drawLine (layout (30.0f, 0.0f, 0.0f, 0.0f).getX(), ruleY,
                layout (86.0f, 0.0f, 0.0f, 0.0f).getX(), ruleY, 2.5f);

    // Section captions, large enough to read at 1x.
    drawSilk (g, "CHARACTER", layout (kBankX, 102.0f, kBankW, 12.0f), eec::ui::metrics::legendSize,
              eec::ui::col::creamDim, juce::Justification::centredLeft, 0.22f);
    const char* knobNames[3] = { "DRIVE", "INTERACTION", "OUTPUT" };
    for (int i = 0; i < 3; ++i)
        drawSilk (g, knobNames[i], layout (kKnobColX[i], 102.0f, kKnobColW, 12.0f),
                  eec::ui::metrics::legendSize, eec::ui::col::creamDim,
                  juce::Justification::centred, 0.22f);
    drawSilk (g, "OUT", layout (kMeterX - 30.0f, 102.0f, kMeterW + 30.0f, 12.0f),
              eec::ui::metrics::legendSize, eec::ui::col::creamDim,
              juce::Justification::centredRight, 0.22f);

    // Meter scale, printed in the gutter so the bar itself stays clean.
    for (int db : { -6, -12, -24, -36, -48 })
    {
        const float t = (float) (db + 60) / 60.0f;
        const float y = layout (0.0f, kMeterY + kMeterH * (1.0f - t), 0.0f, 0.0f).getY();
        drawSilk (g, juce::String (db), layout (kMeterX - 40.0f, kMeterY + kMeterH * (1.0f - t) - 5.0f,
                                              30.0f, 10.0f), 8.5f, eec::ui::col::creamFaint,
                  juce::Justification::centredRight, 0.02f);
        g.setColour (eec::ui::col::hair);
        g.drawLine (layout (kMeterX - 7.0f, 0.0f, 0.0f, 0.0f).getX(), y,
                    layout (kMeterX - 1.0f, 0.0f, 0.0f, 0.0f).getX(), y, 1.0f);
    }

    // Bottom status band: a rule above it, load bar and the console readouts.
    const float bandY = layout (0.0f, 318.0f, 0.0f, 0.0f).getY();
    g.setColour (eec::ui::col::hair);
    g.drawLine (layout (220.0f, 0.0f, 0.0f, 0.0f).getX(), bandY,
                layout (790.0f, 0.0f, 0.0f, 0.0f).getX(), bandY, 1.0f);

    drawSilk (g, "LOAD", layout (220.0f, 348.0f, 40.0f, 12.0f), 8.5f,
              eec::ui::col::creamFaint, juce::Justification::centredLeft, 0.20f);

    // Footer: latency (live), hint, maker.
    const float footerY = layout (0.0f, 374.0f, 0.0f, 0.0f).getY();
    g.setColour (eec::ui::col::hair);
    g.drawLine (layout (30.0f, 0.0f, 0.0f, 0.0f).getX(), footerY,
                layout (870.0f, 0.0f, 0.0f, 0.0f).getX(), footerY, 1.0f);
    drawSilk (g, "SHIFT = FINE DRAG - DOUBLE-CLICK = DEFAULT", layout (250.0f, 378.0f, 380.0f, 12.0f),
              eec::ui::metrics::footerSize, eec::ui::col::creamDim, juce::Justification::centred, 0.16f);
    drawSilk (g, "EEFL - EON CONSOLE", layout (650.0f, 378.0f, 220.0f, 12.0f),
              eec::ui::metrics::footerSize, eec::ui::col::creamDim, juce::Justification::centredRight, 0.18f);
}

void EecEditor::paint (juce::Graphics& g)
{
    g.fillAll (eec::ui::col::desk);
    if (panelCache.isNull())
        rebuildPanel();
    g.drawImage (panelCache, getLocalBounds().toFloat());

    // Knob values, printed large under each knob.
    const juce::String* const values[3] = { &driveValue, &interactionValue, &outputValue };
    for (int i = 0; i < 3; ++i)
        drawSilk (g, *values[i], layout (kKnobColX[i], 292.0f, kKnobColW, 20.0f),
                  eec::ui::metrics::valueSize, eec::ui::col::cream, juce::Justification::centred, 0.10f);

    drawSilk (g, channelValue, layout (kWellX, kWellY, kWellW, kWellH), eec::ui::metrics::numberSize,
              proc.isLinkActive() && ! EecProcessor::isBus ? eec::ui::col::amber : eec::ui::col::cream,
              juce::Justification::centred, 0.08f);

    drawSilk (g, loadValue, layout (256.0f, 348.0f, 108.0f, 14.0f), 11.0f, eec::ui::col::cream,
              juce::Justification::centredRight, 0.06f);
    drawSilk (g, neighbourValue, layout (384.0f, 324.0f, 180.0f, 13.0f), 10.0f,
              eec::ui::col::cream, juce::Justification::centredLeft, 0.14f);
    drawSilk (g, consoleValue, layout (384.0f, 342.0f, 180.0f, 13.0f), 10.0f,
              eec::ui::col::creamDim, juce::Justification::centredLeft, 0.14f);
    drawSilk (g, characterValue, layout (566.0f, 316.0f, 224.0f, 22.0f), 14.0f,
              eec::ui::col::cream, juce::Justification::centredLeft, 0.16f);
    drawSilk (g, channelMode, layout (566.0f, 342.0f, 224.0f, 13.0f), 9.5f,
              eec::ui::col::creamDim, juce::Justification::centredLeft, 0.16f);

    drawSilk (g, latencyValue, layout (30.0f, 378.0f, 220.0f, 12.0f), eec::ui::metrics::footerSize,
              eec::ui::col::creamDim, juce::Justification::centredLeft, 0.16f);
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
        if (characterButtons[(size_t) i] != nullptr)
            characterButtons[(size_t) i]->setToggleState (i == character, juce::dontSendNotification);

    linkButton.setToggleState (proc.apvts.getRawParameterValue (eec::params::link)->load() > 0.5f,
                               juce::dontSendNotification);

    const auto& prof = eec::characterProfile (character);
    const double driveDb = (double) proc.apvts.getRawParameterValue (eec::params::drive)->load() / 10.0 * prof.driveDbMax;

    juce::String nextDrive;
    nextDrive << juce::String (driveDb, 1) << " dB";
    setText (driveValue, nextDrive);

    juce::String nextInteraction;
    nextInteraction << (int) std::lround (proc.apvts.getRawParameterValue (eec::params::interaction)->load()) << " %";
    setText (interactionValue, nextInteraction);

    const double outDb = (double) proc.apvts.getRawParameterValue (eec::params::output)->load();
    juce::String nextOutput;
    nextOutput << (outDb >= 0.0 ? "+" : "") << juce::String (outDb, 1) << " dB";
    setText (outputValue, nextOutput);

    const int manual = (int) std::lround (proc.apvts.getRawParameterValue (eec::params::channel)->load());
    const int resolved = proc.getResolvedChannel();
    setText (channelValue, juce::String (resolved).paddedLeft ('0', 2));
    setText (channelMode, manual > 0 ? "MODE MANUAL" : "MODE AUTO");

    const int links = proc.getLiveChannelCount();
    const int neighbours = proc.getLeakContributors();
    const float load = proc.getConsoleLoad();

    juce::String nextLoad;
    nextLoad << juce::String (load * 100.0f, 0) << " %";
    setText (loadValue, nextLoad);

    juce::String nextNeighbours;
    nextNeighbours << "NEIGHBOURS " << neighbours;
    setText (neighbourValue, nextNeighbours);

    juce::String nextConsole;
    nextConsole << (proc.isLinkActive() ? "LINKED " : "LINK OFF ") << links << " CH";
    setText (consoleValue, nextConsole);

    setText (characterValue, juce::String (prof.name).toUpperCase());

    juce::String nextLatency;
    nextLatency << "LATENCY " << proc.getLatencySamples() << " SMP";
    setText (latencyValue, nextLatency);

    outMeter.setLevel (proc.getOutputPeak());
    loadBar.setValue (load);
}
