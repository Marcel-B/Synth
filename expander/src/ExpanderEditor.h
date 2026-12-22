#pragma once

#include "Compact.h"
#include "ExpanderProcessor.h"
#include "Keyboard.h"
#include "NightCity.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace tonwerkexpander
{
using tonwerkui::Section;

/**
 * The filter's response as the knobs set it (cyan, dim) and where the newest voice's envelope has moved it now
 * (yellow): turning the mode knob shows the lowpass bending through the notch into the highpass.
 */
class ResponseView : public juce::Component, private juce::Timer
{
public:
    explicit ResponseView(ExpanderProcessor&);
    void paint(juce::Graphics&) override;
    void refresh();
    /** The filter's gain at `hz` with the cutoff at `cutoff`, in dB (the analog prototype; enough for a picture). */
    static float responseDb(const Settings& s, float cutoff, float hz);

private:
    void timerCallback() override { refresh(); }

    ExpanderProcessor& processor;
    Settings shown;
    float cutoffNow = 1200.0f;
    bool sounding = false;
};

class FilterSection : public Section
{
public:
    explicit FilterSection(ExpanderProcessor&);
    void resized() override;
    ResponseView view;
};

/**
 * The same controls on pages for a phone's screen (`tonwerkui::CompactEditor`), at most ten places a page: the filter's
 * response above its knobs, the two oscillators behind one tab (VCO 1, VCO 2). The Hardware-Blatt is not on them.
 */
std::vector<tonwerkui::CompactPage> expanderPages(ExpanderProcessor& processor);

/** The scope over the panels, its caption naming the newest note and how many voices sound. */
class ExpanderEditor : public juce::AudioProcessorEditor, public tonwerkui::BarActions, private juce::Timer
{
public:
    explicit ExpanderEditor(ExpanderProcessor&);
    ~ExpanderEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    /** In a host the frame's bar holds the Hardware-Blatt, since the header is gone. */
    std::vector<Action> barActions() override
    {
        return { { tonwerkui::tr("Hardware-Blatt"),
                   tonwerkui::tr("Speichert die Reglerstellungen dieses Klangs fürs Hardware-Modul als Bild"),
                   [this] { exportHardwareSheet(); } } };
    }

private:
    void timerCallback() override;
    void choosePreset(int index);
    /** Saves the patch as a picture of the hardware module's knob positions (`drawHardwareSheet`). */
    void exportHardwareSheet();

    ExpanderProcessor& synth;
    tonwerkui::LookAndFeel lookAndFeel;
    tonwerkui::SoundMenu presets;
    tonwerkui::StepButton previous { "<" }, next { ">" };
    juce::TextButton hardwareSheet { tonwerkui::tr("Hardware-Blatt") };
    std::unique_ptr<juce::FileChooser> chooser;
    tonwerkui::ScopeView scope;
    Section osc1, osc2;
    FilterSection filter;
    Section filterEnvelope, ampEnvelope;
    Section lfo, voices, effects;
    tonwerkui::Keyboard keyboard;
    juce::String shownPreset, shownCaption;
    std::vector<int> menu;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ExpanderEditor)
};
} // namespace tonwerkexpander
