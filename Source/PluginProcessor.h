/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>


//==============================================================================
/**
*/

class KaveenaRamkissoonAssignment2 : public juce::AudioProcessor
{
public:
    float boost = 1.0f;
    bool partyEnabled = false;

    enum class Channel { Left, Right };
    enum class PanningMode { OriginalChannel, Fixed, PingPong };
    enum class BufferMode { Linked, Independent };

    // stores per-delay-line user parameters for scheduling and mixing
    struct DelayParams
    {
        bool enabled = true;
        Channel channel = Channel::Left;
        float timeSeconds = 0.5f;
        float wet = 0.5f;
        float feedback = 0.5f;
        bool zenoEnabled = false;
        PanningMode panningMode = PanningMode::OriginalChannel;
        float leftPan = 1.0f;
        float pingPongFrequency = 0.5f;
    };

    // groups global engine settings + all configured delay lines
    struct EngineConfig
    {
        BufferMode bufferMode = BufferMode::Linked;
        float dry = 1.0f;
        std::vector<DelayParams> lines;
    };

    //==============================================================================
    KaveenaRamkissoonAssignment2();
    ~KaveenaRamkissoonAssignment2() override = default;

    //==============================================================================
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
#endif

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // queues a new engine configuration from the gui thread for audio-thread adoption
    bool requestConfig(const EngineConfig& config);

private:
    static constexpr float maxDelaySeconds = 3.0f;
    static constexpr std::size_t slotCount = 3;

    // represents one scheduled echo event and its optional recursive continuation
    struct EchoEvent
    {
        int64_t dueSample = 0;
        float amplitude = 0.0f;
        int nextIntervalSamples = 0;
        int nextEvent = -1;
    };

    // tracks runtime scheduler state for one delay line across processing blocks
    struct LineState
    {
        double pingPongPhase = 0.0;
        std::vector<EchoEvent> events;
        std::vector<int> bucketHeads;
        int freeEventHead = -1;
    };

    // owns one fully prepared processing engine and all of its runtime buffers
    struct Engine
    {
        struct PartyState
        {
            juce::AudioBuffer<float> capture;
            int captureLength = 0;
            int writePos = 0;
            bool active = false;
            int triggerCountdown = 0;
            int loopStart = 0;
            int loopLength = 1;
            int loopPos = 0;
            int remainingSamples = 0;
            uint32_t rng = 0x12345678u;
        };

        BufferMode bufferMode = BufferMode::Linked;
        float dry = 1.0f;
        std::vector<DelayParams> lines;
        std::vector<LineState> states;

        PartyState party;

        juce::AudioBuffer<float> linkedBuffer;
        std::vector<juce::AudioBuffer<float>> independentBuffers;
        int linkedWritePosition = 0;
        std::vector<int> independentWritePositions;

        std::vector<float> feedbackLeftByLine;
        std::vector<float> feedbackRightByLine;

        int64_t absoluteSample = 0;
        int bufferLength = 0;
    };

    // marks lifecycle states for each engine slot during lock-free swapping
    enum class SlotState : uint8_t { Free, Writing, Pending, Active };

    // pairs an engine instance with an atomic state flag for safe handoff
    struct Slot
    {
        Engine engine;
        std::atomic<SlotState> state { SlotState::Free };
    };

    // finds an available slot that can be written without disturbing active processing
    int findFreeSlot() const;
    
    // flips a prepared slot to pending and updates active or pending ownership
    bool publishSlot(int slotIndex);
    
    // allocates and initializes all runtime data needed by an engine instance
    void initEngine(Engine& engine, const EngineConfig& config);
    
    // primes the delay scheduler freelist and event buckets for one delay line
    void initScheduler(LineState& state, int maxDelaySamples);
    
    // atomically adopts any pending engine at a block boundary
    void adoptPending();
    
    // runs the configured delay engine for the current audio buffer
    void runEngine(Engine& engine, juce::AudioBuffer<float>& buffer);
    
    // inserts an echo event into the scheduler with timing and feedback metadata
    void scheduleEcho(LineState& state, int64_t dueSample, float amplitude, int nextIntervalSamples);
    
    // returns a consumed echo event back to the scheduler freelist
    void releaseEcho(LineState& state, int eventIndex);

    void initParty(Engine& engine);
    void processPartySample(Engine& engine, float inL, float inR, float& outL, float& outR);
    float randomUnit(Engine::PartyState& state);

    std::array<Slot, slotCount> slots;
    int activeSlot = 0;
    double rate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KaveenaRamkissoonAssignment2)
};
