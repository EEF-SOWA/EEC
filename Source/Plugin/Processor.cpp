#include "Processor.h"
#include "Editor.h"

#include <cmath>

namespace {

constexpr auto kSlotKind = EecProcessor::isBus ? eec::link::SlotKind::bus
                                               : eec::link::SlotKind::channel;

// How strongly the other channels' load reaches this channel's supply rail.
constexpr double kExternalWeight = 0.7;

// Bus units draw tolerances from a different range than channel strips.
constexpr uint32_t kBusSeedOffset = 500;

} // namespace

EecProcessor::EecProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EEC", createLayout()),
      link (eec::link::Registry::shared(), kSlotKind)
{
    pDrive       = apvts.getRawParameterValue (eec::params::drive);
    pCharacter   = apvts.getRawParameterValue (eec::params::character);
    pInteraction = apvts.getRawParameterValue (eec::params::interaction);
    pOutput      = apvts.getRawParameterValue (eec::params::output);
    pChannel     = apvts.getRawParameterValue (eec::params::channel);
    pLink        = apvts.getRawParameterValue (eec::params::link);

    int ch = link.assignAutoChannel (eec::link::Registry::nowMs());
    if (ch <= 0)
        ch = 1 + juce::Random::getSystemRandom().nextInt (eec::link::kMaxChannelNumber);
    assignedChannel.store (ch);

    for (auto& c : cores)
        c.setSelfLoadWeight (isBus ? 1.0 : 0.3);

    startTimer (1000);
}

EecProcessor::~EecProcessor()
{
    stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout EecProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { eec::params::drive, 1 }, "Drive",
        NormalisableRange<float> (0.0f, 10.0f, 0.01f), isBus ? 2.0f : 3.0f));

    StringArray names;
    for (int i = 0; i < eec::kAvailableCharacters; ++i)
        names.add (eec::characterProfile (i).name);
    layout.add (std::make_unique<AudioParameterChoice> (
        ParameterID { eec::params::character, 1 }, "Character", names,
        std::min (1, eec::kAvailableCharacters - 1)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { eec::params::interaction, 1 }, "Interaction",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { eec::params::output, 1 }, "Output",
        NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    layout.add (std::make_unique<AudioParameterInt> (
        ParameterID { eec::params::channel, 1 }, "Channel", 0, eec::link::kMaxChannelNumber, 0,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
        {
            return v == 0 ? String ("Auto") : String (v);
        })));

    layout.add (std::make_unique<AudioParameterBool> (
        ParameterID { eec::params::link, 1 }, "Link", true));

    return layout;
}

bool EecProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void EecProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    blockCapacity = std::max (32, samplesPerBlock);
    for (auto& c : cores)
        c.prepare (sampleRate, blockCapacity);
    busLink.prepare (sampleRate, blockCapacity);
    cfgCharacter = -1;
    cfgChannel = -1;
    setLatencySamples (cores[0].latencySamples());
}

int EecProcessor::getResolvedChannel() const noexcept
{
    const int manual = (int) std::lround (pChannel->load());
    return manual > 0 ? manual : assignedChannel.load();
}

void EecProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
    if (blockCapacity <= 0)
        return;

    const int numCh = std::min (2, std::min (buffer.getNumChannels(), getTotalNumOutputChannels()));

    const int character = std::clamp ((int) std::lround (pCharacter->load()), 0, eec::kAvailableCharacters - 1);
    const int channel = getResolvedChannel();
    if (character != cfgCharacter || channel != cfgChannel)
    {
        const uint32_t seed = (uint32_t) channel + (isBus ? kBusSeedOffset : 0u);
        for (int s = 0; s < 2; ++s)
            cores[(size_t) s].configure (character, seed, s);
        cfgCharacter = character;
        cfgChannel = channel;
    }

    const auto& prof = eec::characterProfile (character);
    // Crosstalk trim of this physical unit; the leak lane is mono, so side 0.
    cfgLeakDb = (double) prof.leakDb + eec::makeTolerance ((uint32_t) channel, 0, character).leakDb;
    eec::ChannelTargets t;
    t.driveDb = (double) pDrive->load() / 10.0 * prof.driveDbMax;
    t.interaction = (double) pInteraction->load() / 100.0;
    t.outputDb = (double) pOutput->load();

    const int64_t now = eec::link::Registry::nowMs();
    const bool linkOn = pLink->load() > 0.5f && link.isConnected();
    linkActive.store (linkOn);
    if (linkOn)
    {
        const auto agg = link.aggregate (now);
        liveChannels.store (agg.liveChannels);
        if (isBus)
            t.noiseExtraDb = 10.0 * std::log10 (1.0 + agg.liveChannels);   // summing noise gain
        else
            t.externalLoad = kExternalWeight * std::sqrt (std::max (0.0, agg.otherChannelPower))
                           / eec::kLoadReference;

        const double loadUnits = isBus ? (double) agg.liveChannels / 8.0 : t.externalLoad / 3.0;
        consoleLoad.store ((float) std::clamp (loadUnits, 0.0, 1.0));
    }
    else
    {
        liveChannels.store (0);
        consoleLoad.store (0.0f);
    }

    // Crosstalk is a console-wide property: it follows the Interaction knob and
    // only exists while the link is up. The bus unit receives the full mix
    // already, so it neither publishes nor hears the leak rail.
    const double leakGain = (! isBus && linkOn)
                                ? std::pow (10.0, cfgLeakDb / 20.0) * t.interaction
                                : 0.0;
    int contributors = 0;

    for (int start = 0; start < numSamples; start += blockCapacity)
    {
        const int len = std::min (blockCapacity, numSamples - start);
        for (int s = 0; s < numCh; ++s)
            cores[(size_t) s].process (buffer.getWritePointer (s, start), len, t);

        // Link off means the strip leaves the console entirely: it stops
        // publishing, and neighbours drop its lane within kFreshMs. Even a
        // silent strip keeps publishing while linked, so a muted neighbour
        // still bleeds the way a real console does.
        if (! isBus && linkOn)
        {
            float* ptrs[2] = { buffer.getWritePointer (0, start),
                               numCh > 1 ? buffer.getWritePointer (1, start) : nullptr };
            contributors = busLink.process (ptrs, numCh, len, link, channel, 1, leakGain, now);
        }
    }
    leakCount.store (contributors);

    double power = 0.0;
    for (int s = 0; s < numCh; ++s)
        power += cores[(size_t) s].meanSquare();
    power = numCh > 0 ? power / numCh : 0.0;
    // Bus slots only heartbeat; their own level must not count as channel load.
    link.publish ((linkOn && ! isBus) ? (float) power : 0.0f, now);

    float peak = 0.0f;
    for (int s = 0; s < numCh; ++s)
        peak = std::max (peak, buffer.getMagnitude (s, 0, numSamples));
    if (std::isfinite (peak) && peak > outputPeak.load())
        outputPeak.store (peak);
}

void EecProcessor::timerCallback()
{
    const int manual = (int) std::lround (pChannel->load());
    link.maintain (eec::link::Registry::nowMs(), manual > 0 ? manual : assignedChannel.load());
}

void EecProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("assignedChannel", assignedChannel.load(), nullptr);
    state.setProperty ("stateVersion", 1, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void EecProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    // A saved session keeps its console channel (= the same physical unit).
    const int saved = (int) tree.getProperty ("assignedChannel", 0);
    if (saved >= 1 && saved <= eec::link::kMaxChannelNumber)
    {
        assignedChannel.store (saved);
        link.setChannel (saved);
    }
    apvts.replaceState (tree);
}

juce::AudioProcessorEditor* EecProcessor::createEditor()
{
    return new EecEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EecProcessor();
}
