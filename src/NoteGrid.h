#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>

namespace hg
{
inline constexpr int gridSize = 16;
inline constexpr int minNote = 0;
inline constexpr int maxNote = 127;

enum class Layout
{
    rows16Pads = 0,
    isomorphic4ths = 1,
    minorScale = 2
};

enum class AudioMode
{
    cleanSine = 0,
    shortClick = 1,
    muteMidi = 2
};

/** MIDI note for a grid cell.

    column       - 0..15 from the left
    rowFromBottom- 0..15 from the bottom
*/
inline int noteForCell (Layout layout, int rootNote, int column, int rowFromBottom) noexcept
{
    int note = rootNote;

    switch (layout)
    {
        case Layout::rows16Pads:
            note = rootNote + rowFromBottom;
            break;

        case Layout::isomorphic4ths:
            note = rootNote + column + rowFromBottom * 5;
            break;

        case Layout::minorScale:
        {
            static constexpr int minorScale[] = { 0, 2, 3, 5, 7, 8, 10 };
            const int degree = column + rowFromBottom * 3;
            note = rootNote + (degree / 7) * 12 + minorScale[degree % 7];
            break;
        }

        default:
            break;
    }

    return juce::jlimit (minNote, maxNote, note);
}

/** Ableton Live-style note name: middle C (60) is C3. */
inline juce::String noteName (int midiNote)
{
    return juce::MidiMessage::getMidiNoteName (midiNote, true, true, 3);
}

} // namespace hg
