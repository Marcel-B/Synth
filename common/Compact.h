#pragma once

#include "NightCity.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <vector>

/**
 * An editor for a screen too small for the full one (a phone): the plugin's panels sorted onto pages, one page at a
 * time, its knobs as large as the room allows. A plugin names its pages (`CompactPage`); the panels are the same
 * `Section`s as in the full editor, laid out at their own size and then scaled up as far as the page still fits, so a
 * page with few knobs gets large ones. Each page exists three times, its panels as one row of knobs, as two and as
 * three: a wide, low screen is filled better by rows of large knobs than by one row with half the height left empty.
 * Every page has the same knob size, the largest at which all of them fit (within limits; below the least a page
 * scrolls), and each page takes the arrangement that fits at it, first one that puts its panels side by side. Displays that only decorate (envelope curves, the oscilloscope, the keyboard)
 * are left out; the app puts keys and scope under the editor on demand. A display that is part of playing (Tonwerk
 * Granular's grains) goes above a page's panels (`CompactPage::display`).
 */
namespace tonwerkui
{
/** One page: its name on the tab and its panels, each one row of controls. */
struct CompactPage
{
    struct Panel
    {
        juce::String title;
        Section::Row row;
    };

    juce::String title;
    std::vector<Panel> panels;
    /**
     * A display above the panels, across the page's whole width, for a plugin whose picture is part of playing it
     * (Tonwerk Granular's source and grains). It takes the height the panels leave, at least `displayLeast` points;
     * it is made once and kept while the editor lives, shown only with its page.
     */
    std::function<std::unique_ptr<juce::Component>()> display {};
    int displayLeast = 0;
    /**
     * Pages behind one tab, chosen by a row of buttons above them (their titles), for a plugin with several of the
     * same part (Tonwerk DX's six operators). The tab's own panels and display are then unused. Tabs naming the same
     * `choiceGroup` keep one choice: an operator chosen on one is the operator on the other.
     */
    std::vector<CompactPage> choices {};
    juce::String choiceGroup {};
};

class CompactEditor : public juce::AudioProcessorEditor
{
public:
    /**
     * As small as a knob gets (60 points a place at scale 1): the size of the first prototype's oscillator page,
     * which Marcel set as the least on his iPhone. A page that does not fit at it scrolls.
     */
    static constexpr float kSmallest = 1.05f;
    /**
     * As large as a knob gets: 90 points a place. Marcel found 80 best on the first prototype and then asked for
     * more where the keys are put away; the pages are cut so that all of them reach about 85 on a phone.
     */
    static constexpr float kLargest = 1.5f;
    static constexpr int kTabs = 36;
    /** The component property a host sets to take the header (name, sounds) away. */
    static constexpr const char* kBare = "tonwerkBare";
    /** A menu's height before the page's scale: a finger's 44 points at the scales a phone gets. */
    static constexpr int kMenu = 40;
    /** The row of a tab's choices (`CompactPage::choices`), a finger's height. */
    static constexpr int kChoices = 34;

    CompactEditor(juce::AudioProcessor& owner, juce::AudioProcessorValueTreeState& state, const juce::String& name,
                  const std::vector<CompactPage>& pageList)
        : juce::AudioProcessorEditor(owner), title(name)
    {
        setLookAndFeel(&look);
        look.setPopupFontSize(18.0f);
        setOpaque(true);
        for (const auto& described : pageList)
        {
            auto& entry = *entries.emplace_back(std::make_unique<Entry>());
            const int index = (int) entries.size() - 1;
            entry.group = described.choiceGroup.isNotEmpty() ? described.choiceGroup : juce::String(index);
            if (described.choices.empty())
                entry.leaves.push_back(addPage(state, described, false));
            for (const auto& choice : described.choices)
            {
                entry.leaves.push_back(addPage(state, choice, true));
                auto* button = entry.buttons.add(new Tab(tr(choice.title)));
                // A choice may be a mere number or called as its tab; a screen reader hears which tab's page it is.
                button->setTitle(tr(choice.title) + ", " + tr("Seite in") + " " + tr(described.title));
                const int chosen = entry.buttons.size() - 1;
                button->setClickingTogglesState(true);
                button->setRadioGroupId(2 + index);
                button->setColour(juce::TextButton::buttonOnColourId, colours::panel);
                button->setColour(juce::TextButton::textColourOnId, colours::cyan);
                button->onClick = [this, group = entry.group, chosen] {
                    chosenIn[group] = chosen;
                    layoutPage();
                };
                canvas.addChildComponent(button);
            }

            auto* tab = tabs.add(new Tab(tr(described.title)));
            // A page may be called as a knob on it (Reese, FM).
            tab->setTitle(tr(described.title) + ", " + tr("Seite|Reiter"));
            tab->setClickingTogglesState(true);
            tab->setRadioGroupId(1);
            tab->setColour(juce::TextButton::buttonOnColourId, colours::panel);
            tab->setColour(juce::TextButton::textColourOnId, colours::cyan);
            tab->onClick = [this, index] { show(index); };
            addAndMakeVisible(tab);
        }

        // The factory sounds are the host's programs in every Tonwerk plugin, so one menu serves them all.
        for (int i = 0; i < owner.getNumPrograms(); ++i)
            presets.addItem(owner.getProgramName(i), i + 1);
        presets.setSelectedId(owner.getCurrentProgram() + 1, juce::dontSendNotification);
        presets.setTextWhenNothingSelected(tr("Preset"));
        presets.onChange = [this] {
            if (presets.getSelectedId() > 0)
                processor.setCurrentProgram(presets.getSelectedId() - 1);
        };
        previous.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        for (auto* c : std::initializer_list<juce::Component*> { &presets, &previous, &next, &view })
            addAndMakeVisible(*c);

        view.setViewedComponent(&canvas, false);
        view.setScrollBarsShown(true, false);
        if (! tabs.isEmpty())
            tabs[0]->setToggleState(true, juce::dontSendNotification);
        show(0);
        setSize(756, 380);
    }

    ~CompactEditor() override { setLookAndFeel(nullptr); }

    /** The width of one knob's place on the page shown, in points. */
    float slotWidth() const { return scale * (float) kSlot; }

    /** The buttons choosing among the shown tab's pages (`CompactPage::choices`); empty for a tab without. */
    std::vector<juce::Button*> shownChoices() const
    {
        std::vector<juce::Button*> list;
        if (juce::isPositiveAndBelow(current, (int) entries.size()))
            for (auto* button : entries[(std::size_t) current]->buttons)
                list.push_back(button);
        return list;
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(colours::background);
        if (! titleArea.isEmpty())
            paintTitle(g, titleArea, title);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(kMargin, 0);
        // The app has the sounds in a list of its own and the language in its setup (`HostFrame::setBare`): there the
        // header only cost a row of the phone's height.
        const bool bare = getProperties()[kBare];
        for (auto* c : std::initializer_list<juce::Component*> { &presets, &previous, &next })
            c->setVisible(! bare);
        titleArea = {};
        if (bare)
            area.removeFromTop(kGap);
        else
        {
            auto header = area.removeFromTop(kHeader).reduced(0, 4);
            next.setBounds(header.removeFromRight(40));
            presets.setBounds(header.removeFromRight(juce::jmin(220, header.getWidth() / 3)).reduced(kGap / 2, 0));
            previous.setBounds(header.removeFromRight(40));
            titleArea = header;
        }

        auto row = area.removeFromTop(kTabs);
        const int each = tabs.isEmpty() ? 0 : (row.getWidth() + kGap) / tabs.size();
        // One size of letters for all tabs, the largest at which the longest name fits: left to itself each button
        // shrank its own, and on a narrow screen cut it short (Oszillato...).
        float size = 16.0f;
        for (auto* tab : tabs)
        {
            const float wide = juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(16.0f)),
                                                                      tab->getButtonText());
            size = juce::jmin(size, 16.0f * (float) (each - kGap - 8) / juce::jmax(1.0f, wide));
        }
        for (auto* tab : tabs)
        {
            tab->letters = juce::jmax(9.0f, size);
            tab->setBounds(row.removeFromLeft(each).withTrimmedRight(kGap));
        }
        area.removeFromTop(kGap);
        view.setBounds(area);
        layoutPage();
    }

private:
    /** A page's tab, its name in the size the editor gives all of them. */
    struct Tab : juce::TextButton
    {
        using juce::TextButton::TextButton;
        void paintButton(juce::Graphics& g, bool over, bool down) override
        {
            getLookAndFeel().drawButtonBackground(g, *this,
                                                  findColour(getToggleState() ? buttonOnColourId : buttonColourId),
                                                  over, down);
            g.setColour(findColour(getToggleState() ? textColourOnId : textColourOffId));
            g.setFont(juce::FontOptions(letters));
            g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred, false);
        }
        float letters = 14.0f;
    };

    /** A page's panels in one arrangement. */
    struct Layout
    {
        void add(juce::AudioProcessorValueTreeState& state, const juce::String& panelTitle,
                 std::vector<Section::Row> rows)
        {
            sections.push_back(std::make_unique<Section>(state, panelTitle, std::move(rows)));
            for (auto* child : sections.back()->getChildren())
                if (auto* control = dynamic_cast<Control*>(child))
                    control->setMenuHeight(kMenu);
            holder.addAndMakeVisible(*sections.back());
        }

        juce::Component holder;
        std::vector<std::unique_ptr<Section>> sections;
    };

    struct Page
    {
        /** The panels with one, two and three rows of controls each. */
        std::array<Layout, 3> layouts;
        std::unique_ptr<juce::Component> display;
        int displayLeast = 0;
        /** One of a tab's choices, under the row that chooses it. */
        bool chosen = false;
    };

    /** A tab: its page, or its choices' pages and the buttons choosing among them. */
    struct Entry
    {
        std::vector<std::size_t> leaves;
        juce::String group;
        juce::OwnedArray<Tab> buttons;
    };

    std::size_t addPage(juce::AudioProcessorValueTreeState& state, const CompactPage& described, bool chosen)
    {
        auto& page = *pages.emplace_back(std::make_unique<Page>());
        page.chosen = chosen;
        for (const auto& panel : described.panels)
            for (std::size_t rows = 1; rows <= page.layouts.size(); ++rows)
                page.layouts[rows - 1].add(state, panel.title, inRows(panel.row, rows));
        for (auto& layout : page.layouts)
            canvas.addChildComponent(layout.holder);
        if (described.display)
        {
            page.display = described.display();
            page.displayLeast = described.displayLeast;
            canvas.addChildComponent(*page.display);
        }
        return pages.size() - 1;
    }

    /** The height above the page's panels (the choices' row, the display), in points of the screen. */
    static int reserved(const Page& page)
    {
        return (page.display != nullptr ? page.displayLeast + kGap : 0) + (page.chosen ? kChoices + kGap : 0);
    }

    /**
     * A row of controls cut into `rows` of about the same width, never between two controls that take turns in one
     * place (`Item::when`); a row too short for it (four controls stay one row: an envelope reads left to right) stays
     * whole.
     */
    static std::vector<Section::Row> inRows(const Section::Row& row, std::size_t rows)
    {
        if (rows < 2 || row.size() < 2 * rows + 1)
            return { row };
        const auto slotsOf = [](const Section::Item& item) { return std::max(1, item.slots); };
        int total = 0;
        for (const auto& item : row)
            total += slotsOf(item);
        const int perRow = (total + (int) rows - 1) / (int) rows;

        std::vector<Section::Row> result(1);
        int filled = 0;
        for (std::size_t i = 0; i < row.size(); ++i)
        {
            const bool pair = i > 0 && row[i - 1].when.isNotEmpty() && row[i - 1].when == row[i].when;
            if (filled >= perRow && ! pair && result.size() < rows)
            {
                result.emplace_back();
                filled = 0;
            }
            result.back().push_back(row[i]);
            // A pair shares one place, so its second control takes no room of its own.
            filled += pair ? 0 : slotsOf(row[i]);
        }
        return result;
    }

    void show(int index)
    {
        current = juce::jlimit(0, juce::jmax(0, (int) entries.size() - 1), index);
        layoutPage();
    }

    void step(int direction)
    {
        const int to = processor.getCurrentProgram() + direction;
        if (juce::isPositiveAndBelow(to, processor.getNumPrograms()))
            presets.setSelectedId(to + 1, juce::sendNotificationSync);
    }

    /**
     * The panels left to right at their own size, a new line when one does not fit; returns the height they take, or
     * a height no page has when a panel is wider than the line.
     */
    static int flow(Layout& page, int width, bool place)
    {
        int x = 0, y = 0, lineHeight = 0;
        for (auto& section : page.sections)
        {
            const int w = section->preferredWidth(), h = section->preferredHeight();
            if (w > width && ! place)
                return 1 << 20;
            if (x > 0 && x + w > width)
            {
                y += lineHeight + kGap;
                x = 0;
                lineHeight = 0;
            }
            if (place)
                section->setBounds(x, y, w, h);
            x += w + kGap;
            lineHeight = std::max(lineHeight, h);
        }
        return y + lineHeight;
    }

    /** Whether the panels sit in one line at this width. */
    static bool sideBySide(const Layout& layout, int width)
    {
        int needed = -kGap;
        for (const auto& section : layout.sections)
            needed += section->preferredWidth() + kGap;
        return needed <= width;
    }

    /** Whether some arrangement of the page fits the view at this scale without scrolling. */
    bool fits(Page& page, float s) const
    {
        for (auto& layout : page.layouts)
            if ((float) flow(layout, (int) ((float) view.getWidth() / s), false)
                <= (float) (view.getHeight() - reserved(page)) / s)
                return true;
        return false;
    }

    /** The arrangement a page takes at this scale, see `layoutPage`; null when none fits without scrolling. */
    Layout* fitting(Page& page, float s) const
    {
        const int inner = (int) ((float) view.getWidth() / s);
        const int room = (int) ((float) (view.getHeight() - reserved(page)) / s);
        Layout* chosen = nullptr;
        for (auto& layout : page.layouts)
            if (flow(layout, inner, false) <= room && (chosen == nullptr || ! sideBySide(*chosen, inner))
                && (chosen == nullptr || sideBySide(layout, inner)))
                chosen = &layout;
        return chosen;
    }

    /**
     * One knob size for all pages: the largest at which every page fits, never under the least. A little of it (a
     * few hundredths, more made every knob visibly smaller) is given away where that puts more pages' panels side by side: two envelopes next to each other
     * are worth more than knobs a few points larger.
     */
    float commonScale() const
    {
        float largest = kSmallest;
        for (float s = kLargest; s > kSmallest; s -= 0.025f)
            if (std::all_of(pages.begin(), pages.end(), [&](const auto& page) { return fits(*page, s); }))
            {
                largest = s;
                break;
            }
        const auto beside = [this](float s) {
            const int inner = (int) ((float) view.getWidth() / s);
            return std::count_if(pages.begin(), pages.end(), [&](const auto& page) {
                auto* layout = fitting(*page, s);
                return layout != nullptr && sideBySide(*layout, inner);
            });
        };
        float best = largest;
        auto most = beside(largest);
        for (float s = largest - 0.025f; s >= std::max(kSmallest, largest * 0.97f); s -= 0.025f)
            if (const auto count = beside(s); count > most)
            {
                most = count;
                best = s;
            }
        return best;
    }

    void layoutPage()
    {
        if (entries.empty() || view.getWidth() <= 0 || view.getHeight() <= 0)
            return;
        for (auto& page : pages)
        {
            for (auto& layout : page->layouts)
                layout.holder.setVisible(false);
            if (page->display != nullptr)
                page->display->setVisible(false);
        }
        for (auto& each : entries)
            for (auto* button : each->buttons)
                button->setVisible(false);

        scale = commonScale();
        // Of the arrangements that fit, the first with the panels side by side (two oscillators to compare), else the
        // one with the fewest rows; when none fits, the one that scrolls least.
        auto& entry = *entries[(std::size_t) current];
        const int picked = juce::jlimit(0, (int) entry.leaves.size() - 1, chosenIn[entry.group]);
        auto& page = *pages[entry.leaves[(std::size_t) picked]];
        // The choices' row on top, its buttons as wide as the tabs' share of the width allows.
        int top = 0;
        if (! entry.buttons.isEmpty())
        {
            auto row = juce::Rectangle<int>(0, 0, view.getWidth(), kChoices);
            const int each = (row.getWidth() + kGap) / entry.buttons.size();
            for (int i = 0; i < entry.buttons.size(); ++i)
            {
                auto* button = entry.buttons[i];
                button->letters = 15.0f;
                button->setBounds(row.removeFromLeft(each).withTrimmedRight(kGap));
                button->setToggleState(i == picked, juce::dontSendNotification);
                button->setVisible(true);
            }
            top = kChoices + kGap;
        }
        const auto w = (float) view.getWidth();
        const int inner = (int) (w / scale);
        Layout* chosen = fitting(page, scale);
        if (chosen == nullptr)
        {
            int least = 1 << 30;
            for (auto& layout : page.layouts)
                if (const int needs = flow(layout, inner, false); needs < least)
                {
                    least = needs;
                    chosen = &layout;
                }
        }

        const int width = (int) (w / scale);
        const int height = flow(*chosen, width, true);
        int used = 0;
        for (const auto& section : chosen->sections)
            used = std::max(used, section->getRight());
        // The display takes what the panels leave, the panels sit under it; without one they are in the middle of
        // the room, so a page with few knobs does not sit in a corner.
        const float dx = std::max(0.0f, (w - (float) used * scale) * 0.5f);
        float dy = (float) top + std::max(0.0f, ((float) (view.getHeight() - top) - (float) height * scale) * 0.5f);
        if (page.display != nullptr)
        {
            const int shown = std::max(page.displayLeast,
                                       view.getHeight() - top - (int) std::ceil((float) height * scale) - kGap);
            page.display->setBounds(0, top, view.getWidth(), shown);
            page.display->setVisible(true);
            dy = (float) (top + shown + kGap);
        }
        chosen->holder.setTransform({});
        chosen->holder.setBounds(0, 0, width, height);
        chosen->holder.setTransform(juce::AffineTransform::scale(scale).translated(dx, dy));
        chosen->holder.setVisible(true);
        canvas.setSize(view.getWidth(), juce::jmax(view.getHeight(), (int) std::ceil(dy + (float) height * scale)));
    }

    LookAndFeel look;
    juce::String title;
    juce::Rectangle<int> titleArea;
    juce::OwnedArray<Tab> tabs;
    SoundMenu presets;
    StepButton previous { "<" }, next { ">" };
    juce::Viewport view;
    juce::Component canvas;
    std::vector<std::unique_ptr<Page>> pages;
    std::vector<std::unique_ptr<Entry>> entries;
    std::map<juce::String, int> chosenIn;
    int current = 0;
    float scale = 1.0f;
};
} // namespace tonwerkui
