#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>
#include <limits>

HoverGrid16AudioProcessor::HoverGrid16AudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void HoverGrid16AudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    triggerFifo.reset();

    for (auto& voice : voices)
        voice = {};

    for (auto& pending : pendingNoteOffs)
        pending = {};
}

void HoverGrid16AudioProcessor::releaseResources()
{
}

bool HoverGrid16AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();

    if (output != juce::AudioChannelSet::mono() && output != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void HoverGrid16AudioProcessor::pushTrigger (int midiNote) noexcept
{
    if (midiNote < 0 || midiNote > 127)
        return;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    triggerFifo.prepareToWrite (1, start1, size1, start2, size2);

    if (size1 > 0)
        triggerStorage[(size_t) start1].note = midiNote;
    else if (size2 > 0)
        triggerStorage[(size_t) start2].note = midiNote;

    triggerFifo.finishedWrite (size1 + size2);
}

void HoverGrid16AudioProcessor::scheduleNoteOff (int note) noexcept
{
    PendingNoteOff* slot = nullptr;

    for (auto& pending : pendingNoteOffs)
    {
        if (pending.note < 0)
        {
            slot = &pending;
            break;
        }
    }

    if (slot == nullptr)
    {
        // Queue is saturated (extremely unlikely): recycle the oldest entry.
        slot = &pendingNoteOffs[0];

        for (auto& pending : pendingNoteOffs)
            if (pending.samplesLeft < slot->samplesLeft)
                slot = &pending;
    }

    slot->note = note;
    slot->samplesLeft = juce::roundToInt (noteOffDelaySeconds * currentSampleRate);
}

void HoverGrid16AudioProcessor::handleTrigger (int note, juce::MidiBuffer& midiOut, hg::AudioMode mode) noexcept
{
    if (note < 0 || note > 127)
        return;

    // If this note is still sounding (its Note Off has not been sent yet),
    // send the Note Off first so the new Note On retriggers cleanly.
    for (auto& pending : pendingNoteOffs)
    {
        if (pending.note == note)
        {
            midiOut.addEvent (juce::MidiMessage::noteOff (1, note), 0);
            pending.note = -1;
        }
    }

    midiOut.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) triggerVelocity), 0);

    scheduleNoteOff (note);

    if (mode != hg::AudioMode::muteMidi)
        startVoice (note, mode);
}

void HoverGrid16AudioProcessor::startVoice (int note, hg::AudioMode mode) noexcept
{
    Voice* target = nullptr;

    for (auto& voice : voices)
    {
        if (! voice.active)
        {
            target = &voice;
            break;
        }
    }

    if (target == nullptr)
    {
        // All voices busy: steal the quietest one.
        float quietest = std::numeric_limits<float>::max();

        for (auto& voice : voices)
        {
            const float level = voice.currentLevel();

            if (level < quietest)
            {
                quietest = level;
                target = &voice;
            }
        }
    }

    if (target == nullptr)
        return;

    const double frequency = 440.0 * std::pow (2.0, (note - 69) / 12.0);
    const double decaySeconds = mode == hg::AudioMode::shortClick ? clickDecaySeconds
                                                                  : sineDecaySeconds;

    target->active = true;
    target->inAttack = true;
    target->note = note;
    target->phase = 0.0f;
    target->phaseIncrement = (float) (juce::MathConstants<double>::twoPi * frequency / currentSampleRate);
    target->envelope = 0.0f;
    target->attackIncrement = (float) (1.0 / (attackSeconds * currentSampleRate));
    target->decayCoefficient = (float) std::exp (-1.0 / (decaySeconds * currentSampleRate));
    target->amplitude = 0.25f;
}

void HoverGrid16AudioProcessor::renderVoices (juce::AudioBuffer<float>& buffer) noexcept
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int sample = 0; sample < numSamples; ++sample)
    {
        float mix = 0.0f;

        for (auto& voice : voices)
        {
            if (! voice.active)
                continue;

            if (voice.inAttack)
            {
                voice.envelope += voice.attackIncrement;

                if (voice.envelope >= 1.0f)
                {
                    voice.envelope = 1.0f;
                    voice.inAttack = false;
                }
            }
            else
            {
                voice.envelope *= voice.decayCoefficient;

                if (voice.envelope < 1.0e-4f)
                {
                    voice.active = false;
                    continue;
                }
            }

            mix += std::sin (voice.phase) * voice.envelope * voice.amplitude;

            voice.phase += voice.phaseIncrement;

            if (voice.phase >= juce::MathConstants<float>::twoPi)
                voice.phase -= juce::MathConstants<float>::twoPi;
        }

        mix = std::tanh (mix);

        for (int channel = 0; channel < numChannels; ++channel)
            buffer.setSample (channel, sample, mix);
    }
}

void HoverGrid16AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();

    buffer.clear();
    midiMessages.clear();

    const auto mode = getAudioMode();

    // Drain triggers pushed by the GUI thread. No locks, no allocations.
    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    triggerFifo.prepareToRead (triggerFifo.getNumReady(), start1, size1, start2, size2);

    for (int i = 0; i < size1; ++i)
        handleTrigger (triggerStorage[(size_t) (start1 + i)].note, midiMessages, mode);

    for (int i = 0; i < size2; ++i)
        handleTrigger (triggerStorage[(size_t) (start2 + i)].note, midiMessages, mode);

    triggerFifo.finishedRead (size1 + size2);

    // Emit scheduled Note Offs at sample-accurate offsets.
    for (auto& pending : pendingNoteOffs)
    {
        if (pending.note < 0)
            continue;

        pending.samplesLeft -= numSamples;

        if (pending.samplesLeft <= 0)
        {
            const int offset = juce::jlimit (0, juce::jmax (0, numSamples - 1),
                                            numSamples + pending.samplesLeft);
            midiMessages.addEvent (juce::MidiMessage::noteOff (1, pending.note), offset);
            pending.note = -1;
        }
    }

    if (mode == hg::AudioMode::muteMidi)
    {
        for (auto& voice : voices)
            voice.active = false;
    }
    else
    {
        renderVoices (buffer);
    }
}

juce::AudioProcessorEditor* HoverGrid16AudioProcessor::createEditor()
{
    return new HoverGrid16AudioProcessorEditor (*this);
}

void HoverGrid16AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement state ("HoverGrid16State");
    state.setAttribute ("layout", layout.load());
    state.setAttribute ("root", rootNote.load());
    state.setAttribute ("audioMode", audioMode.load());

    copyXmlToBinary (state, destData);
}

void HoverGrid16AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto state = getXmlFromBinary (data, sizeInBytes);

    if (state == nullptr || ! state->hasTagName ("HoverGrid16State"))
        return;

    layout.store (juce::jlimit (0, 2, state->getIntAttribute ("layout", 0)));
    rootNote.store (juce::jlimit (0, 127, state->getIntAttribute ("root", 36)));
    audioMode.store (juce::jlimit (0, 2, state->getIntAttribute ("audioMode", 0)));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HoverGrid16AudioProcessor();
}
