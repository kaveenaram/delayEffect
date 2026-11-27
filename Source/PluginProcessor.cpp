/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace {
constexpr float kMinDelaySeconds = 0.001f;
}

//==============================================================================
KaveenaRamkissoonAssignment2::KaveenaRamkissoonAssignment2()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
    )
#endif
{
}

//==============================================================================
const juce::String KaveenaRamkissoonAssignment2::getName() const {
    return JucePlugin_Name;
}

bool KaveenaRamkissoonAssignment2::acceptsMidi() const {
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool KaveenaRamkissoonAssignment2::producesMidi() const {
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool KaveenaRamkissoonAssignment2::isMidiEffect() const {
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double KaveenaRamkissoonAssignment2::getTailLengthSeconds() const {
    return maxDelaySeconds;
}

int KaveenaRamkissoonAssignment2::getNumPrograms() {
    return 1;
}

int KaveenaRamkissoonAssignment2::getCurrentProgram() {
    return 0;
}

void KaveenaRamkissoonAssignment2::setCurrentProgram(int index) {
    juce::ignoreUnused(index);
}

const juce::String KaveenaRamkissoonAssignment2::getProgramName(int index) {
    juce::ignoreUnused(index);
    return {};
}

void KaveenaRamkissoonAssignment2::changeProgramName(int index, const juce::String& newName) {
    juce::ignoreUnused(index, newName);
}

//==============================================================================
void KaveenaRamkissoonAssignment2::prepareToPlay(double sampleRate, int samplesPerBlock) {
    // this sets baseline sample-rate dependent resources and seeds a default delay line
    // it also prepares the first active engine so audio can run immediately on first block
    juce::ignoreUnused(samplesPerBlock);

    // host sample rate fallback keeps calculations valid during unusual init states
    rate = sampleRate > 0.0 ? sampleRate : 44100.0;
    boost = 1.0f;

    EngineConfig initConfig;
    initConfig.bufferMode = BufferMode::Linked;
    initConfig.dry = 1.0f;
    initConfig.lines.emplace_back();

    activeSlot = 0;

    for (auto& slot : slots) {
        slot.state.store(SlotState::Free, std::memory_order_release);
    }

    slots[0].state.store(SlotState::Writing, std::memory_order_release);
    initEngine(slots[0].engine, initConfig);
    slots[0].state.store(SlotState::Active, std::memory_order_release);
}

void KaveenaRamkissoonAssignment2::releaseResources() {
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool KaveenaRamkissoonAssignment2::isBusesLayoutSupported(const BusesLayout& layouts) const {
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    const auto output = layouts.getMainOutputChannelSet();

    if (output != juce::AudioChannelSet::mono()
        && output != juce::AudioChannelSet::stereo()) {
        return false;
    }

#if ! JucePlugin_IsSynth
    if (output != layouts.getMainInputChannelSet()) {
        return false;
    }
#endif

    return true;
#endif
}
#endif

//==============================================================================
void KaveenaRamkissoonAssignment2::processBlock(
    juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer& midiMessages) {
    
    juce::ScopedNoDenormals noDenormals;

    // midi is not used here
    midiMessages.clear();

    const int inCh = getTotalNumInputChannels();
    const int outCh = getTotalNumOutputChannels();
    const int numSamp = buffer.getNumSamples();

    // clear output channels with no input
    for (int ch = inCh; ch < outCh; ++ch) {
        buffer.clear(ch, 0, numSamp);
    }

    if (numSamp == 0 || outCh == 0) {
        return;
    }

    // create a prepared configuration only at a block boundary
    adoptPending();

    // the audio thread owns this engine for the duration of this block
    auto& engine = slots[static_cast<std::size_t>(activeSlot)].engine;
    runEngine(engine, buffer);
}

int KaveenaRamkissoonAssignment2::findFreeSlot() const {
    for (int i = 0; i < static_cast<int>(slots.size()); ++i) {
        if (slots[static_cast<std::size_t>(i)].state.load(std::memory_order_acquire)
            == SlotState::Free) {
            return i;
        }
    }

    return -1;
}

bool KaveenaRamkissoonAssignment2::requestConfig(const EngineConfig& config) {
    // this safely builds a new engine on a free slot without blocking the audio thread
    // once ready it marks that slot as pending for a boundary swap in processblock
    // this api is intended for the gui or message thread as a single writer
    for (const auto& slot : slots) {
        if (slot.state.load(std::memory_order_acquire) == SlotState::Pending) {
            return false;
        }
    }

    const int slotIndex = findFreeSlot();
    if (slotIndex < 0) {
        return false;
    }

    auto& slot = slots[static_cast<std::size_t>(slotIndex)];
    SlotState expected = SlotState::Free;

    // claim one slot atomically so the audio thread never sees partial setup
    if (!slot.state.compare_exchange_strong(
            expected, SlotState::Writing,
            std::memory_order_acq_rel, std::memory_order_acquire)) {
        return false;
    }

    initEngine(slot.engine, config);

    if (publishSlot(slotIndex)) {
        return true;
    }

    expected = SlotState::Writing;
    slot.state.compare_exchange_strong(
        expected, SlotState::Free,
        std::memory_order_release, std::memory_order_relaxed);
    return false;
}

bool KaveenaRamkissoonAssignment2::publishSlot(int slotIndex) {
    if (slotIndex < 0 || slotIndex >= static_cast<int>(slots.size())) {
        return false;
    }

    auto& slot = slots[static_cast<std::size_t>(slotIndex)];
    SlotState expected = SlotState::Writing;

    return slot.state.compare_exchange_strong(
        expected, SlotState::Pending,
        std::memory_order_release, std::memory_order_relaxed);
}

void KaveenaRamkissoonAssignment2::adoptPending() {
    // this promotes one pending slot to active at block boundaries to avoid mid-buffer changes
    const int previousIndex = activeSlot;

    // swap engines only at block boundaries to avoid mid-buffer state changes
    for (int i = 0; i < static_cast<int>(slots.size()); ++i) {
        if (i == previousIndex) {
            continue;
        }

        SlotState expected = SlotState::Pending;
        if (slots[static_cast<std::size_t>(i)].state.compare_exchange_strong(
                expected, SlotState::Active,
                std::memory_order_acq_rel, std::memory_order_acquire)) {
            activeSlot = i;

            // old engine is no longer used after this block-boundary switch
            slots[static_cast<std::size_t>(previousIndex)].state.store(
                SlotState::Free, std::memory_order_release);
            return;
        }
    }
}

//==============================================================================
void KaveenaRamkissoonAssignment2::scheduleEcho(
    LineState& state,
    int64_t dueSample,
    float amplitude,
    int nextIntervalSamples) {
    
    if (std::abs(amplitude) < 1.0e-5f
        || state.freeEventHead < 0
        || state.bucketHeads.empty()) {
        return;
    }

    const int eventIndex = state.freeEventHead;
    auto& event = state.events[static_cast<std::size_t>(eventIndex)];

    // pop from freelist then insert into the due-time bucket
    state.freeEventHead = event.nextEvent;

    event.dueSample = dueSample;
    event.amplitude = amplitude;
    event.nextIntervalSamples = juce::jmax(1, nextIntervalSamples);

    const auto bucketCount = static_cast<int>(state.bucketHeads.size());
    const int bucket = static_cast<int>(dueSample % bucketCount);
    event.nextEvent = state.bucketHeads[static_cast<std::size_t>(bucket)];
    state.bucketHeads[static_cast<std::size_t>(bucket)] = eventIndex;
}

void KaveenaRamkissoonAssignment2::releaseEcho(LineState& state, int eventIndex) {
    if (eventIndex < 0 || eventIndex >= static_cast<int>(state.events.size())) {
        return;
    }

    auto& event = state.events[static_cast<std::size_t>(eventIndex)];
    event.nextEvent = state.freeEventHead;
    state.freeEventHead = eventIndex;
}

void KaveenaRamkissoonAssignment2::runEngine(Engine& engine, juce::AudioBuffer<float>& buffer) {
    // this is the main dsp loop for dry mix delay taps zeno scheduling and feedback writes
    // each sample is processed in read-then-write order so taps never see same-sample writes
    
    const int numSamp = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    if (numSamp == 0 || numCh == 0 || engine.bufferLength < 2) {
        return;
    }

    const bool isStereo = numCh >= 2;
    const int bufLen = engine.bufferLength;
    float* outL = buffer.getWritePointer(0);
    float* outR = isStereo ? buffer.getWritePointer(1) : nullptr;

    const int lineCount = static_cast<int>(engine.lines.size());

    if (engine.states.size() != engine.lines.size()
        || engine.feedbackLeftByLine.size() != engine.lines.size()
        || engine.feedbackRightByLine.size() != engine.lines.size()) {
        return;
    }

    if (engine.bufferMode == BufferMode::Linked
        && (engine.linkedBuffer.getNumChannels() < 2
            || engine.linkedBuffer.getNumSamples() < bufLen)) {
        return;
    }

    // process one sample at a time so zeno scheduling can run at sample precision
    for (int sample = 0; sample < numSamp; ++sample) {
        const float inL = outL[sample];
        const float inR = isStereo ? outR[sample] : 0.0f;

        // this is an extra feature for originality
        float sourceL = inL;
        float sourceR = inR;
        processPartySample(engine, sourceL, sourceR, sourceL, sourceR);

        const float delayInR = isStereo ? sourceR : sourceL;
        const float dry = juce::jlimit(0.0f, 1.0f, engine.dry);

        float wetL = inL * dry;
        float wetR = inR * dry;
        float fbL = 0.0f;
        float fbR = 0.0f;

        // first read taps and process due zeno events then write after all reads complete
        // read phase gathers taps and feedback contributions before any writes
        for (int lineIndex = 0; lineIndex < lineCount; ++lineIndex) {
            const auto index = static_cast<std::size_t>(lineIndex);
            const auto& p = engine.lines[index];
            auto& state = engine.states[index];

            engine.feedbackLeftByLine[index] = 0.0f;
            engine.feedbackRightByLine[index] = 0.0f;

            if (!p.enabled) {
                continue;
            }

            const int ch = p.channel == Channel::Left ? 0 : 1;
            const float wet = juce::jlimit(0.0f, 1.0f, p.wet);
            const float fb = juce::jlimit(0.0f, 1.0f, p.feedback);
            const int delaySamp = juce::jlimit(
                1, bufLen - 1,
                static_cast<int>(std::round(
                    juce::jlimit(kMinDelaySeconds, maxDelaySeconds, p.timeSeconds) * rate)));

            float gainL = 0.0f;
            float gainR = 0.0f;

            switch (p.panningMode) {
                case PanningMode::OriginalChannel:
                    gainL = ch == 0 ? 1.0f : 0.0f;
                    gainR = ch == 1 ? 1.0f : 0.0f;
                    break;

                case PanningMode::Fixed: {
                    const float leftPan = juce::jlimit(0.0f, 1.0f, p.leftPan);
                    gainL = leftPan;
                    gainR = 1.0f - leftPan;
                    break;
                }

                case PanningMode::PingPong: {
                    const float pan = 0.5f + 0.5f
                        * static_cast<float>(std::sin(state.pingPongPhase));
                    gainL = std::cos(pan * juce::MathConstants<float>::halfPi);
                    gainR = std::sin(pan * juce::MathConstants<float>::halfPi);
                    break;
                }
            }

            if (p.zenoEnabled) {
                // scheduler storage is prepared before publication not on audio thread
                if (state.events.empty() || state.bucketHeads.empty()) {
                    continue;
                }

                const int bucketCount = static_cast<int>(state.bucketHeads.size());
                const int bucket = static_cast<int>(engine.absoluteSample % bucketCount);
                int eventIndex = state.bucketHeads[static_cast<std::size_t>(bucket)];
                state.bucketHeads[static_cast<std::size_t>(bucket)] = -1;

                while (eventIndex >= 0) {
                    auto& event = state.events[static_cast<std::size_t>(eventIndex)];
                    const int nextIndex = event.nextEvent;

                    if (event.dueSample > engine.absoluteSample) {
                        event.nextEvent = state.bucketHeads[static_cast<std::size_t>(bucket)];
                        state.bucketHeads[static_cast<std::size_t>(bucket)] = eventIndex;
                    } else {
                        const float echo = event.amplitude;
                        wetL += echo * gainL;
                        wetR += echo * gainR;

                        const float nextAmp = echo * 0.5f;

                        // next zeno echo is scheduled separately and this feedback supports line interaction
                        if (engine.bufferMode == BufferMode::Linked) {
                            if (ch == 0) {
                                engine.feedbackRightByLine[index] += nextAmp;
                            } else {
                                engine.feedbackLeftByLine[index] += nextAmp;
                            }
                        } else {
                            if (ch == 0) {
                                engine.feedbackLeftByLine[index] += nextAmp;
                            } else {
                                engine.feedbackRightByLine[index] += nextAmp;
                            }
                        }

                        if (std::abs(nextAmp) < 1.0e-5f || event.nextIntervalSamples <= 1) {
                            releaseEcho(state, eventIndex);
                        } else {
                            event.amplitude = nextAmp;
                            event.nextIntervalSamples = juce::jmax(1, event.nextIntervalSamples / 2);
                            event.dueSample = engine.absoluteSample + event.nextIntervalSamples;

                            const int nextBucket = static_cast<int>(event.dueSample % bucketCount);
                            event.nextEvent = state.bucketHeads[static_cast<std::size_t>(nextBucket)];
                            state.bucketHeads[static_cast<std::size_t>(nextBucket)] = eventIndex;
                        }
                    }

                    eventIndex = nextIndex;
                }
            } else {
                float tap = 0.0f;

                if (engine.bufferMode == BufferMode::Linked) {
                    const int readPos = (engine.linkedWritePosition - delaySamp + bufLen) % bufLen;
                    tap = engine.linkedBuffer.getSample(ch, readPos);
                } else {
                    const auto& delay = engine.independentBuffers[index];
                    const int writePos = engine.independentWritePositions[index];
                    const int readPos = (writePos - delaySamp + bufLen) % bufLen;
                    tap = delay.getSample(ch, readPos);
                }

                wetL += tap * wet * gainL;
                wetR += tap * wet * gainR;

                // wet zero should not feed inaudible tap content back into the delay
                const float fbSample = wet > 0.0f ? tap * fb : 0.0f;

                if (engine.bufferMode == BufferMode::Linked) {
                    // shared-buffer mode cross-feeds opposite channel
                    if (ch == 0) {
                        engine.feedbackRightByLine[index] += fbSample;
                    } else {
                        engine.feedbackLeftByLine[index] += fbSample;
                    }
                } else {
                    // independent mode keeps each line feedback in its own channel
                    if (ch == 0) {
                        engine.feedbackLeftByLine[index] += fbSample;
                    } else {
                        engine.feedbackRightByLine[index] += fbSample;
                    }
                }
            }

            const double freq = juce::jlimit(0.0, 20.0, static_cast<double>(p.pingPongFrequency));
            state.pingPongPhase += juce::MathConstants<double>::twoPi * freq / rate;
            if (state.pingPongPhase >= juce::MathConstants<double>::twoPi) {
                state.pingPongPhase -= juce::MathConstants<double>::twoPi;
            }
        }

        // reduce per-line feedback into the shared accumulators
        for (int lineIndex = 0; lineIndex < lineCount; ++lineIndex) {
            const auto index = static_cast<std::size_t>(lineIndex);
            fbL += engine.feedbackLeftByLine[index];
            fbR += engine.feedbackRightByLine[index];
        }

        // each sample can start a new zeno chain from configured line timing and wet amount
        for (int lineIndex = 0; lineIndex < lineCount; ++lineIndex) {
            const auto index = static_cast<std::size_t>(lineIndex);
            const auto& p = engine.lines[index];

            if (!p.enabled || !p.zenoEnabled) {
                continue;
            }

            auto& state = engine.states[index];
            if (state.events.empty() || state.bucketHeads.empty()) {
                continue;
            }

            const int ch = p.channel == Channel::Left ? 0 : 1;
            float source = ch == 0 ? sourceL : delayInR;

            if (engine.bufferMode == BufferMode::Linked) {
                // other lines can feed this line but not its own contribution
                if (ch == 0) {
                    source += fbL - engine.feedbackLeftByLine[index];
                } else {
                    source += fbR - engine.feedbackRightByLine[index];
                }
            }

            const int firstStep = juce::jlimit(
                1, bufLen - 1,
                static_cast<int>(std::round(
                    juce::jlimit(0.001f, maxDelaySeconds, p.timeSeconds) * rate)));

            scheduleEcho(
                state,
                engine.absoluteSample + firstStep,
                source * juce::jlimit(0.0f, 1.0f, p.wet),
                firstStep);
        }

        // send off writes only after every tap is read
        if (engine.bufferMode == BufferMode::Linked) {
            engine.linkedBuffer.setSample(
                0,
                engine.linkedWritePosition,
                sourceL + fbL);
            engine.linkedBuffer.setSample(
                1,
                engine.linkedWritePosition,
                delayInR + fbR);
            engine.linkedWritePosition = (engine.linkedWritePosition + 1) % bufLen;
        } else {
            for (int lineIndex = 0; lineIndex < lineCount; ++lineIndex) {
                const auto index = static_cast<std::size_t>(lineIndex);
                auto& delay = engine.independentBuffers[index];
                int& writePos = engine.independentWritePositions[index];

                delay.setSample(0, writePos, sourceL + engine.feedbackLeftByLine[index]);
                delay.setSample(1, writePos, delayInR + engine.feedbackRightByLine[index]);

                writePos = (writePos + 1) % bufLen;
            }
        }

        const float outBoost = juce::jmax(0.0f, boost);

        if (isStereo) {
            outL[sample] = wetL * outBoost;
            outR[sample] = wetR * outBoost;
        } else {
            outL[sample] = (wetL + wetR) * outBoost;
        }

        ++engine.absoluteSample;
    }
}

//==============================================================================
void KaveenaRamkissoonAssignment2::initScheduler(LineState& state, int maxDelaySamples) {
    // this builds a fixed-size event pool and freelist so zeno scheduling allocates nothing in audio
    // one chain per sample can start and each chain reuses its event node later
    const int bucketCount = maxDelaySamples + 2;
    const int poolCap = maxDelaySamples + 8;

    state.events.clear();
    state.events.resize(static_cast<std::size_t>(poolCap));
    state.bucketHeads.assign(static_cast<std::size_t>(bucketCount), -1);

    // initialize freelist links for constant-time event reuse
    for (int i = 0; i < poolCap; ++i) {
        state.events[static_cast<std::size_t>(i)].nextEvent =
            (i + 1 < poolCap) ? i + 1 : -1;
    }

    state.freeEventHead = poolCap > 0 ? 0 : -1;
    state.pingPongPhase = 0.0;
}

void KaveenaRamkissoonAssignment2::initEngine(Engine& engine, const EngineConfig& config) {
    // this sanitizes config values then allocates all per-engine buffers and runtime state
    // linked mode uses one shared history while independent mode uses one history per line
    engine.bufferMode = config.bufferMode;
    engine.dry = juce::jlimit(0.0f, 1.0f, config.dry);
    engine.lines = config.lines;

    // clamp all user parameters once up front to simplify audio-thread math
    for (auto& line : engine.lines) {
        line.timeSeconds = juce::jlimit(0.001f, maxDelaySeconds, line.timeSeconds);
        line.wet = juce::jlimit(0.0f, 1.0f, line.wet);
        line.feedback = juce::jlimit(0.0f, 1.0f, line.feedback);
        line.leftPan = juce::jlimit(0.0f, 1.0f, line.leftPan);
        line.pingPongFrequency = juce::jlimit(0.0f, 20.0f, line.pingPongFrequency);
    }

    const int lineCount = static_cast<int>(engine.lines.size());
    engine.bufferLength = juce::jmax(2, static_cast<int>(std::ceil(rate * maxDelaySeconds)) + 1);
    engine.absoluteSample = 0;
    engine.linkedWritePosition = 0;

    // linked mode shares one stereo history while independent mode allocates per-line histories
    if (engine.bufferMode == BufferMode::Linked) {
        engine.linkedBuffer.setSize(2, engine.bufferLength, false, true, false);
        engine.linkedBuffer.clear();
        engine.independentBuffers.clear();
        engine.independentWritePositions.clear();
    } else {
        engine.linkedBuffer.setSize(0, 0);
        engine.independentBuffers.clear();
        engine.independentBuffers.resize(static_cast<std::size_t>(lineCount));
        engine.independentWritePositions.assign(static_cast<std::size_t>(lineCount), 0);

        for (auto& delay : engine.independentBuffers) {
            delay.setSize(2, engine.bufferLength, false, true, false);
            delay.clear();
        }
    }

    engine.states.clear();
    engine.states.resize(static_cast<std::size_t>(lineCount));
    engine.feedbackLeftByLine.assign(static_cast<std::size_t>(lineCount), 0.0f);
    engine.feedbackRightByLine.assign(static_cast<std::size_t>(lineCount), 0.0f);
    initParty(engine);

    const int maxDelaySamples = static_cast<int>(std::ceil(rate * maxDelaySeconds));

    // only zeno lines need scheduler state
    for (int i = 0; i < lineCount; ++i) {
        auto& state = engine.states[static_cast<std::size_t>(i)];
        const auto& p = engine.lines[static_cast<std::size_t>(i)];

        if (p.enabled && p.zenoEnabled) {
            initScheduler(state, maxDelaySamples);
        } else {
            // release old scheduler memory on this non-audio thread
            std::vector<EchoEvent>().swap(state.events);
            std::vector<int>().swap(state.bucketHeads);
            state.freeEventHead = -1;
            state.pingPongPhase = 0.0;
        }
    }
}

//==============================================================================
bool KaveenaRamkissoonAssignment2::hasEditor() const {
    return true;
}

juce::AudioProcessorEditor* KaveenaRamkissoonAssignment2::createEditor() {
    return new KaveenaRamkissoonAssignment2Editor(*this);
}

void KaveenaRamkissoonAssignment2::getStateInformation(juce::MemoryBlock& destData) {
    destData.reset();
}

void KaveenaRamkissoonAssignment2::setStateInformation(const void* data, int sizeInBytes) {
    juce::ignoreUnused(data, sizeInBytes);
}

// party mode is an extra feature i wanted to add that occasionally freezes short slices
// it then repeats those slices with small random timing offsets before feeding them into delay
// when disabled it passes input through untouched and keeps normal delay behavior intact

namespace {
constexpr float kPartyCaptureSeconds = 1.50f;
constexpr float kPartyMinLoopSeconds = 0.10f;
constexpr float kPartyMaxLoopSeconds = 0.30f;
constexpr float kPartyMinGapSeconds = 0.30f;
constexpr float kPartyMaxGapSeconds = 1.20f;
}


float KaveenaRamkissoonAssignment2::randomUnit(Engine::PartyState& state) {
    state.rng = state.rng * 1664525u + 1013904223u;
    return static_cast<float>((state.rng >> 8) & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

void KaveenaRamkissoonAssignment2::initParty(Engine& engine) {
    auto& party = engine.party;
    party.captureLength = juce::jmax(64, static_cast<int>(std::round(rate * kPartyCaptureSeconds)));
    party.capture.setSize(2, party.captureLength, false, true, false);
    party.capture.clear();
    party.writePos = 0;
    party.active = false;
    party.loopStart = 0;
    party.loopLength = 1;
    party.loopPos = 0;
    party.remainingSamples = 0;

    const int minGap = juce::jmax(32, static_cast<int>(std::round(rate * kPartyMinGapSeconds)));
    const int maxGap = juce::jmax(minGap + 1, static_cast<int>(std::round(rate * kPartyMaxGapSeconds)));
    party.triggerCountdown = minGap + static_cast<int>(randomUnit(party) * static_cast<float>(maxGap - minGap));
}

void KaveenaRamkissoonAssignment2::processPartySample(Engine& engine, float inL, float inR, float& outL, float& outR) {
    auto& party = engine.party;
    outL = inL;
    outR = inR;

    if (party.captureLength <= 0) {
        return;
    }

    party.capture.setSample(0, party.writePos, inL);
    party.capture.setSample(1, party.writePos, inR);

    if (!partyEnabled) {
        party.active = false;
    } else {
        if (!party.active) {
            --party.triggerCountdown;
            if (party.triggerCountdown <= 0) {
                const int minLoop = juce::jmax(24, static_cast<int>(std::round(rate * kPartyMinLoopSeconds)));
                const int maxLoop = juce::jmax(minLoop + 1, static_cast<int>(std::round(rate * kPartyMaxLoopSeconds)));
                party.loopLength = minLoop + static_cast<int>(randomUnit(party) * static_cast<float>(maxLoop - minLoop));
                party.loopLength = juce::jlimit(1, party.captureLength - 1, party.loopLength);

                const int availableSpan = juce::jmax(1, party.captureLength - party.loopLength);
                const int offset = static_cast<int>(randomUnit(party) * static_cast<float>(availableSpan));
                party.loopStart = (party.writePos - offset - party.loopLength + party.captureLength) % party.captureLength;
                party.loopPos = 0;
                party.remainingSamples = party.loopLength * (2 + static_cast<int>(randomUnit(party) * 5.0f));
                party.active = true;
            }
        }

        if (party.active) {
            int readPos = party.loopStart + party.loopPos;
            readPos %= party.captureLength;

            if (randomUnit(party) < 0.015f) {
                const int jitter = static_cast<int>((randomUnit(party) - 0.5f) * 10.0f);
                readPos = (readPos + jitter + party.captureLength) % party.captureLength;
            }

            outL = party.capture.getSample(0, readPos);
            outR = party.capture.getSample(1, readPos);

            party.loopPos = (party.loopPos + 1) % party.loopLength;
            --party.remainingSamples;

            if (party.remainingSamples <= 0) {
                party.active = false;
                const int minGap = juce::jmax(32, static_cast<int>(std::round(rate * kPartyMinGapSeconds)));
                const int maxGap = juce::jmax(minGap + 1, static_cast<int>(std::round(rate * kPartyMaxGapSeconds)));
                party.triggerCountdown = minGap + static_cast<int>(randomUnit(party) * static_cast<float>(maxGap - minGap));
            }
        }
    }

    party.writePos = (party.writePos + 1) % party.captureLength;
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new KaveenaRamkissoonAssignment2();
}
