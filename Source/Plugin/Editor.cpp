#include "Editor.h"

#include "../DSP/Character.h"

namespace
{
constexpr float kBankX = 30.0f, kBankY = 86.0f, kBankW = 138.0f;
constexpr float kBankH = 30.0f, kBankGap = 4.0f;
constexpr float kKnobColX[3] = { 190.0f, 330.0f, 470.0f };
constexpr float kKnobColW = 132.0f;
constexpr float kKnobTop = 90.0f, kKnobSize = 120.0f;
constexpr float kConsoleX = 632.0f, kConsoleW = 136.0f;
constexpr float kChannelKnobY = 176.0f, kChannelKnobSize = 60.0f;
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
    setResizeLimits (656, 250, 1312, 500);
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
    g.setFont (eec::ui::Look::silk (juce::jmax (6.0f, height * designScale), kerning));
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

    linkButton.setBounds (layout (704.0f, 12.0f, 96.0f, 32.0f).toNearestInt());

    const float knobCentreY = kKnobTop + kKnobSize * 0.5f;
    drive.slider.setBounds (centredKnob (kKnobColX[0] + kKnobColW * 0.5f, knobCentreY, kKnobSize).toNearestInt());
    interaction.slider.setBounds (centredKnob (kKnobColX[1] + kKnobColW * 0.5f, knobCentreY, kKnobSize).toNearestInt());
    output.slider.setBounds (centredKnob (kKnobColX[2] + kKnobColW * 0.5f, knobCentreY, kKnobSize).toNearestInt());
    channel.slider.setBounds (centredKnob (kConsoleX + kConsoleW * 0.5f, kChannelKnobY, kChannelKnobSize).toNearestInt());

    outMeter.setBounds (layout (782.0f, 76.0f, 18.0f, 174.0f).toNearestInt());
    loadBar.setBounds (layout (kConsoleX, 86.0f, kConsoleW, 13.0f).toNearestInt());

    panelCache = {};
}

void EecEditor::rebuildPanel()
{
    const int w = juce::jmax (1, getWidth()), h = juce::jmax (1, getHeight());
    panelCache = juce::Image (juce::Image::ARGB, w * 2, h * 2, true);
    juce::Graphics g (panelCache);
    g.addTransform (juce::AffineTransform::scale (2.0f));

    const auto plate = layout (8.0f, 8.0f, 804.0f, 296.0f);

    // Matte faceplate with a light top edge, so the panel reads as solid
    // hardware rather than a flat rectangle.
    juce::ColourGradient plateGrad (eec::ui::col::panel.brighter (0.05f), plate.getTopLeft(),
                                     eec::ui::col::panel.darker (0.18f), plate.getBottomLeft(), false);
    g.setGradientFill (plateGrad);
    g.fillRoundedRectangle (plate, eec::ui::metrics::corner);
    g.setColour (juce::Colours::white.withAlpha (0.055f));
    g.drawRoundedRectangle (plate.reduced (0.5f), eec::ui::metrics::corner, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (plate.reduced (1.5f), eec::ui::metrics::corner, 1.0f);

    // Wordmark and model line.
    drawSilk (g, "EEC", layout (30.0f, 6.0f, 220.0f, 38.0f), 28.0f, eec::ui::col::cream,
              juce::Justification::centredLeft, 0.22f);
    drawSilk (g, EecProcessor::isBus ? "EON E-SERIES CONSOLE - SUMMING BUS"
                                     : "EON E-SERIES CONSOLE - ANALOG SUMMING CHANNEL",
              layout (32.0f, 44.0f, 420.0f, 11.0f), 7.6f, eec::ui::col::creamFaint,
              juce::Justification::centredLeft, 0.20f);
#if EEC_DEMO
    drawSilk (g, "DEMO", layout (232.0f, 12.0f, 60.0f, 14.0f), 9.0f, eec::ui::col::red,
              juce::Justification::centredLeft, 0.18f);
#endif

    // Channel readout well; the number itself is painted live.
    eec::ui::Look::drawWell (g, layout (596.0f, 10.0f, 96.0f, 34.0f), 3.0f);
    drawSilk (g, "CHANNEL", layout (596.0f, 45.0f, 96.0f, 9.0f), 6.6f, eec::ui::col::creamFaint,
              juce::Justification::centred, 0.22f);

    // Header rule with a red brand segment at its left.
    g.setColour (eec::ui::col::hair);
    g.drawLine (layout (30.0f, 64.0f, 0.0f, 0.0f).getX(), layout (0.0f, 64.0f, 0.0f, 0.0f).getY(),
                layout (790.0f, 64.0f, 0.0f, 0.0f).getX(), layout (0.0f, 64.0f, 0.0f, 0.0f).getY(), 1.0f);
    g.setColour (eec::ui::col::red);
    g.drawLine (layout (30.0f, 64.0f, 0.0f, 0.0f).getX(), layout (0.0f, 64.0f, 0.0f, 0.0f).getY(),
                layout (66.0f, 64.0f, 0.0f, 0.0f).getX(), layout (0.0f, 64.0f, 0.0f, 0.0f).getY(), 2.0f);

    // Section captions.
    drawSilk (g, "CHARACTER", layout (kBankX, 70.0f, kBankW, 9.0f), 7.0f, eec::ui::col::creamDim,
              juce::Justification::centredLeft, 0.22f);
    drawSilk (g, "CONSOLE", layout (kConsoleX, 70.0f, kConsoleW, 9.0f), 7.0f, eec::ui::col::creamDim,
              juce::Justification::centredLeft, 0.22f);

    const char* knobNames[3] = { "DRIVE", "INTERACTION", "OUTPUT" };
    for (int i = 0; i < 3; ++i)
        drawSilk (g, knobNames[i], layout (kKnobColX[i], 78.0f, kKnobColW, 11.0f), 7.4f,
                  eec::ui::col::creamDim, juce::Justification::centred, 0.22f);

    drawSilk (g, "CHANNEL", layout (kConsoleX, 138.0f, kConsoleW, 9.0f), 6.6f, eec::ui::col::creamDim,
              juce::Justification::centred, 0.22f);

    // Footer rule and the two static prints (latency and the hint are live).
    const float footerY = layout (0.0f, 264.0f, 0.0f, 0.0f).getY();
    g.setColour (eec::ui::col::hair);
    g.drawLine (layout (30.0f, 264.0f, 0.0f, 0.0f).getX(), footerY,
                layout (790.0f, 264.0f, 0.0f, 0.0f).getX(), footerY, 1.0f);
    drawSilk (g, "SHIFT = FINE DRAG - DOUBLE-CLICK = DEFAULT", layout (250.0f, 272.0f, 320.0f, 11.0f),
              6.6f, eec::ui::col::creamFaint, juce::Justification::centred, 0.20f);
    drawSilk (g, "EEFL - EON CONSOLE", layout (630.0f, 272.0f, 160.0f, 11.0f),
              6.6f, eec::ui::col::creamFaint, juce::Justification::centredRight, 0.22f);
}

void EecEditor::paint (juce::Graphics& g)
{
    g.fillAll (eec::ui::col::desk);
    if (panelCache.isNull())
        rebuildPanel();
    g.drawImage (panelCache, getLocalBounds().toFloat());

    // Live readouts: knob values, channel number, console status, latency.
    const juce::String* const values[3] = { &driveValue, &interactionValue, &outputValue };
    for (int i = 0; i < 3; ++i)
        drawSilk (g, *values[i], layout (kKnobColX[i], 214.0f, kKnobColW, 12.0f),
                  7.6f, eec::ui::col::cream, juce::Justification::centred, 0.12f);

    drawSilk (g, channelValue, layout (596.0f, 10.0f, 96.0f, 34.0f), 16.0f,
              proc.isLinkActive() && ! EecProcessor::isBus ? eec::ui::col::amber : eec::ui::col::cream,
              juce::Justification::centred, 0.10f);

    drawSilk (g, loadValue, layout (kConsoleX, 100.0f, kConsoleW, 10.0f), 6.4f, eec::ui::col::creamFaint,
              juce::Justification::centredRight, 0.14f);
    drawSilk (g, neighbourValue, layout (kConsoleX, 114.0f, kConsoleW, 10.0f), 6.4f,
              eec::ui::col::creamDim, juce::Justification::centredLeft, 0.16f);
    drawSilk (g, channelMode, layout (kConsoleX, 216.0f, kConsoleW, 10.0f), 6.4f,
              eec::ui::col::creamDim, juce::Justification::centred, 0.20f);
    drawSilk (g, consoleValue, layout (kConsoleX, 230.0f, kConsoleW, 10.0f), 6.4f,
              eec::ui::col::creamFaint, juce::Justification::centred, 0.14f);

    drawSilk (g, latencyValue, layout (30.0f, 272.0f, 200.0f, 11.0f), 6.6f,
              eec::ui::col::creamFaint, juce::Justification::centredLeft, 0.20f);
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
    juce::String nextChannel;
    nextChannel << juce::String (resolved).paddedLeft ('0', 2);
    setText (channelValue, nextChannel);
    setText (channelMode, manual > 0 ? "MANUAL" : "AUTO");

    const int links = proc.getLiveChannelCount();
    const int neighbours = proc.getLeakContributors();
    const float load = proc.getConsoleLoad();

    juce::String nextLoad;
    nextLoad << juce::String (load * 100.0f, 1) << " % LOAD";
    setText (loadValue, nextLoad);

    juce::String nextNeighbours;
    nextNeighbours << "NEIGHBOURS " << neighbours;
    setText (neighbourValue, nextNeighbours);

    juce::String nextConsole;
    nextConsole << (proc.isLinkActive() ? "LINKED " : "LINK OFF ") << juce::String (links)
                << " CH - " << juce::String (prof.name).toUpperCase();
    setText (consoleValue, nextConsole);

    juce::String nextLatency;
    nextLatency << "LATENCY " << proc.getLatencySamples() << " SMP";
    setText (latencyValue, nextLatency);

    outMeter.setLevel (proc.getOutputPeak());
    loadBar.setValue (load);
}