#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>

#include "NoteGrid.h"

class HoverGrid16AudioProcessor final : public juce::AudioProcessor
{
public:
    HoverGrid16AudioProcessor();
    ~HoverGrid16AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Called from the GUI thread. Lock-free, never allocates. */
    void pushTrigger (int midiNote) noexcept;

    hg::Layout getLayout() const noexcept
    {
        return static_cast<hg::Layout> (layout.load (std::memory_order_relaxed));
    }

    int getRootNote() const noexcept
    {
        return rootNote.load (std::memory_order_relaxed);
    }

    hg::AudioMode getAudioMode() const noexcept
    {
        return static_cast<hg::AudioMode> (audioMode.load (std::memory_order_relaxed));
    }

    void setLayout (hg::Layout value) noexcept
    {
        layout.store (static_cast<int> (value), std::memory_order_relaxed);
    }

    void setRootNote (int value) noexcept
    {
        rootNote.store (value, std::memory_order_relaxed);
    }

    void setAudioMode (hg::AudioMode value) noexcept
    {
        audioMode.store (static_cast<int> (value), std::memory_order_relaxed);
    }

private:
    static constexpr int fifoCapacity = 512;
    static constexpr int numVoices = 24;
    static constexpr int maxPendingNoteOffs = 128;
    static constexpr int triggerVelocity = 108; // ~0.85 * 127
    static constexpr double noteOffDelaySeconds = 0.06;
    static constexpr double attackSeconds = 0.002;
    static constexpr double sineDecaySeconds = 0.065;
    static constexpr double clickDecaySeconds = 0.015;

    struct Trigger
    {
        int note = -1;
    };

    struct Voice
    {
        bool active = false;
        bool inAttack = false;
        int note = -1;
        float phase = 0.0f;
        float phaseIncrement = 0.0f;
        float envelope = 0.0f;
        float attackIncrement = 0.0f;
        float decayCoefficient = 0.0f;
        float amplitude = 0.25f;

        float currentLevel() const noexcept { return active ? envelope * amplitude : 0.0f; }
    };

    struct PendingNoteOff
    {
        int note = -1;
        int samplesLeft = 0;
    };

    void handleTrigger (int note, juce::MidiBuffer& midiOut, hg::AudioMode mode) noexcept;
    void scheduleNoteOff (int note) noexcept;
    void startVoice (int note, hg::AudioMode mode) noexcept;
    void renderVoices (juce::AudioBuffer<float>& buffer) noexcept;

    juce::AbstractFifo triggerFifo { fifoCapacity };
    std::array<Trigger, fifoCapacity> triggerStorage {};

    std::array<Voice, numVoices> voices {};
    std::array<PendingNoteOff, maxPendingNoteOffs> pendingNoteOffs {};

    std::atomic<int> layout { static_cast<int> (hg::Layout::rows16Pads) };
    std::atomic<int> rootNote { 36 };
    std::atomic<int> audioMode { static_cast<int> (hg::AudioMode::cleanSine) };

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoverGrid16AudioProcessor)
};
