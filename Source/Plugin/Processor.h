#pragma once
#include <array>
#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/ChannelCore.h"
#include "Link/BusLink.h"
#include "Link/SharedRegistry.h"

#ifndef EEC_IS_BUS
  #define EEC_IS_BUS 0
#endif

namespace eec::params {
inline constexpr const char* drive = "drive";
inline constexpr const char* character = "character";
inline constexpr const char* interaction = "interaction";
inline constexpr const char* output = "output";
inline constexpr const char* channel = "channel";
inline constexpr const char* link = "link";
} // namespace eec::params

class EecProcessor final : public juce::AudioProcessor,
                           private juce::Timer
{
public:
    static constexpr bool isBus = EEC_IS_BUS != 0;

    EecProcessor();
    ~EecProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Editor status (message thread).
    int  getResolvedChannel() const noexcept;
    int  getLiveChannelCount() const noexcept { return liveChannels.load(); }
    bool isLinkActive() const noexcept { return linkActive.load(); }
    int  getLeakContributors() const noexcept { return leakCount.load(); }
    bool isCrossProcess() const noexcept { return link.isCrossProcess(); }
    /** Highest output peak since the last call, so blocks between two UI frames
        are not missed. */
    float takeOutputPeak() noexcept { return outputPeak.exchange (0.0f); }
    /** Shared-console load, normalised so 1.0 = a heavily driven console. */
    float getConsoleLoad() const noexcept { return consoleLoad.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;

    eec::link::Client link;
    eec::link::BusLink busLink;
    std::array<eec::ChannelCore, 2> cores;

    std::atomic<float>* pDrive = nullptr;
    std::atomic<float>* pCharacter = nullptr;
    std::atomic<float>* pInteraction = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pChannel = nullptr;
    std::atomic<float>* pLink = nullptr;

    std::atomic<int> assignedChannel { 1 };
    std::atomic<int> liveChannels { 0 };
    std::atomic<int> leakCount { 0 };
    std::atomic<bool> linkActive { false };
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<float> consoleLoad { 0.0f };

    int cfgCharacter = -1;
    int cfgChannel = -1;
    double cfgLeakDb = -120.0;
    int blockCapacity = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EecProcessor)
};
