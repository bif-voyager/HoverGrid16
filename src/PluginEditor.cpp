#include "PluginEditor.h"

#include <array>
#include <cmath>

namespace
{
const juce::Colour accentColour { 0xff5fe3c0 };
const juce::Colour backgroundColour { 0xff101114 };
const juce::Colour cellColourA { 0xff1c1f25 };
const juce::Colour cellColourB { 0xff23262d };
const juce::Colour cellBorderColour { 0xff2c3038 };
const juce::Colour noteTextColour { 0xff9aa0aa };

class HoverLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    HoverLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1a1c21));
        setColour (juce::ComboBox::textColourId, juce::Colour (0xffc9cdd5));
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff2c3038));
        setColour (juce::ComboBox::arrowColourId, juce::Colour (0xff8a909a));
        setColour (juce::ComboBox::focusedOutlineColourId, accentColour.withAlpha (0.7f));

        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a1c21));
        setColour (juce::PopupMenu::textColourId, juce::Colour (0xffc9cdd5));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accentColour.withAlpha (0.22f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return juce::Font (juce::FontOptions (13.0f));
    }

    juce::Font getPopupMenuFont() override
    {
        return juce::Font (juce::FontOptions (13.0f));
    }
};

} // namespace

class HoverGrid16AudioProcessorEditor::GridComponent final : public juce::Component
{
public:
    explicit GridComponent (HoverGrid16AudioProcessor& p)
        : processor (p)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float cellW = bounds.getWidth() / (float) hg::gridSize;
        const float cellH = bounds.getHeight() / (float) hg::gridSize;

        const auto layout = processor.getLayout();
        const int root = processor.getRootNote();

        for (int row = 0; row < hg::gridSize; ++row)
        {
            for (int col = 0; col < hg::gridSize; ++col)
            {
                const int index = row * hg::gridSize + col;
                const juce::Rectangle<float> cell (col * cellW, row * cellH, cellW, cellH);
                const auto inner = cell.reduced (1.5f);

                const bool alternate = (((col / 4) + (row / 4)) % 2) == 0;
                g.setColour (alternate ? cellColourA : cellColourB);
                g.fillRoundedRectangle (inner, 3.0f);

                g.setColour (cellBorderColour);
                g.drawRoundedRectangle (inner, 3.0f, 1.0f);

                const float flash = flashes[(size_t) index];

                if (flash > 0.001f)
                {
                    g.setColour (accentColour.withAlpha (0.12f + 0.5f * flash));
                    g.fillRoundedRectangle (inner, 3.0f);

                    g.setColour (accentColour.withAlpha (0.3f + 0.7f * flash));
                    g.drawRoundedRectangle (inner, 3.0f, 1.0f + 1.5f * flash);
                }

                if (index == currentIndex)
                {
                    g.setColour (accentColour.withAlpha (0.95f));
                    g.drawRoundedRectangle (inner.reduced (0.5f), 3.0f, 1.6f);
                }

                const int note = hg::noteForCell (layout, root, col, hg::gridSize - 1 - row);

                auto textColour = noteTextColour;

                if (flash > 0.02f)
                    textColour = textColour.interpolatedWith (juce::Colours::white, flash);

                if (index == currentIndex)
                    textColour = juce::Colours::white;

                g.setColour (textColour);
                g.setFont (juce::Font (juce::FontOptions (juce::jlimit (7.5f, 11.5f, cellH * 0.27f))));
                g.drawText (hg::noteName (note), inner, juce::Justification::centred, false);
            }
        }
    }

    void tick()
    {
        bool changed = false;

        for (auto& flash : flashes)
        {
            if (flash > 0.0f)
            {
                flash *= 0.86f;

                if (flash < 0.01f)
                    flash = 0.0f;

                changed = true;
            }
        }

        if (changed)
            repaint();
    }

    void resetHover()
    {
        if (currentIndex >= 0)
        {
            currentIndex = -1;
            repaint();
        }
    }

    void mouseEnter (const juce::MouseEvent& e) override { updateHover (e); }
    void mouseMove (const juce::MouseEvent& e) override { updateHover (e); }
    void mouseDrag (const juce::MouseEvent& e) override { updateHover (e); }

    void mouseExit (const juce::MouseEvent&) override
    {
        resetHover();
    }

private:
    void updateHover (const juce::MouseEvent& e)
    {
        const float cellW = (float) getWidth() / (float) hg::gridSize;
        const float cellH = (float) getHeight() / (float) hg::gridSize;

        if (cellW <= 0.0f || cellH <= 0.0f)
            return;

        const auto pos = e.getPosition();
        const int col = (int) std::floor ((float) pos.x / cellW);
        const int row = (int) std::floor ((float) pos.y / cellH);

        if (col < 0 || col >= hg::gridSize || row < 0 || row >= hg::gridSize)
        {
            resetHover();
            return;
        }

        const int index = row * hg::gridSize + col;

        if (index == currentIndex)
            return;

        currentIndex = index;
        flashes[(size_t) index] = 1.0f;

        processor.pushTrigger (hg::noteForCell (processor.getLayout(),
                                                processor.getRootNote(),
                                                col,
                                                hg::gridSize - 1 - row));

        repaint();
    }

    HoverGrid16AudioProcessor& processor;
    std::array<float, hg::gridSize * hg::gridSize> flashes {};
    int currentIndex = -1;
};

HoverGrid16AudioProcessorEditor::HoverGrid16AudioProcessorEditor (HoverGrid16AudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    lookAndFeel = std::make_unique<HoverLookAndFeel>();

    auto setupBox = [this] (juce::ComboBox& box, const juce::StringArray& items, int selectedId)
    {
        box.addItemList (items, 1);
        box.setSelectedId (selectedId, juce::dontSendNotification);
        box.setLookAndFeel (lookAndFeel.get());
        addAndMakeVisible (box);
    };

    setupBox (layoutBox,
              { "Rows (16 Pads)", "Isomorphic (4ths)", "Minor Scale" },
              (int) processor.getLayout() + 1);

    setupBox (rootBox,
              { "C1 (36)", "C2 (48)", "C3 (60)" },
              juce::jlimit (1, 3, (processor.getRootNote() - 24) / 12));

    setupBox (audioModeBox,
              { "Clean Sine", "Short Click", "Mute (MIDI)" },
              (int) processor.getAudioMode() + 1);

    layoutBox.onChange = [this] { layoutChanged(); };
    rootBox.onChange = [this] { rootChanged(); };
    audioModeBox.onChange = [this] { audioModeChanged(); };

    grid = std::make_unique<GridComponent> (processor);
    addAndMakeVisible (*grid);

    setSize (656, 700);
    setResizable (false, false);

    startTimerHz (60);
}

HoverGrid16AudioProcessorEditor::~HoverGrid16AudioProcessorEditor()
{
    stopTimer();

    layoutBox.setLookAndFeel (nullptr);
    rootBox.setLookAndFeel (nullptr);
    audioModeBox.setLookAndFeel (nullptr);
}

void HoverGrid16AudioProcessorEditor::layoutChanged()
{
    processor.setLayout ((hg::Layout) (layoutBox.getSelectedId() - 1));
    grid->resetHover();
    grid->repaint();
}

void HoverGrid16AudioProcessorEditor::rootChanged()
{
    processor.setRootNote (24 + 12 * rootBox.getSelectedId());
    grid->resetHover();
    grid->repaint();
}

void HoverGrid16AudioProcessorEditor::audioModeChanged()
{
    processor.setAudioMode ((hg::AudioMode) (audioModeBox.getSelectedId() - 1));
}

void HoverGrid16AudioProcessorEditor::timerCallback()
{
    grid->tick();
}

void HoverGrid16AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);

    auto topBar = getLocalBounds().removeFromTop (72);
    g.setColour (juce::Colour (0xff14161a));
    g.fillRect (topBar);

    g.setColour (juce::Colour (0xff22252b));
    g.fillRect (topBar.removeFromBottom (1));
}

void HoverGrid16AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);

    auto top = area.removeFromTop (32);
    const int gap = 12;
    const int boxWidth = (top.getWidth() - 2 * gap) / 3;

    layoutBox.setBounds (top.removeFromLeft (boxWidth));
    top.removeFromLeft (gap);
    rootBox.setBounds (top.removeFromLeft (boxWidth));
    top.removeFromLeft (gap);
    audioModeBox.setBounds (top);

    area.removeFromTop (16);
    grid->setBounds (area);
}
