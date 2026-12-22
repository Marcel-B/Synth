#pragma once

#include "Language.h"

#include <juce_gui_basics/juce_gui_basics.h>

/**
 * What a screen reader (VoiceOver) makes of the editors' controls. JUCE hands it each knob as three things to step
 * through, its name, the knob without one and its value; here a control is one, with its name, its value and steps
 * that get somewhere.
 */
namespace tonwerkui
{
/** `control` is called `name`, and the label that shows the name is no longer a stop of its own. */
void nameForReaders(juce::Component& control, const juce::String& name, juce::Label* shown = nullptr);

/** A control's name with its panel's after it, since every envelope has an attack: what differs is heard first. */
juce::String spokenName(const juce::String& control, const juce::String& panel);

/**
 * A slider for screen readers: its value box is part of it, and a swipe up or down moves it by a fiftieth of its travel
 * from where it stands (JUCE's own step is the parameter's finest, or a hundredth of the range in its unit, which on a
 * cutoff is nothing at the top and an octave at the bottom).
 */
class SpokenSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;
    static constexpr double kSteps = 50.0;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void childrenChanged() override;
};

/** The arrows beside a menu of sounds, "<" and ">", with a name. */
class StepButton : public juce::TextButton
{
public:
    explicit StepButton(const juce::String& arrow) : juce::TextButton(arrow)
    {
        setTitle(arrow == "<" ? tr("Voriger Klang") : tr("Nächster Klang"));
    }
};

/** The menu of a plugin's sounds, with a name; its value is the sound chosen. */
class SoundMenu : public juce::ComboBox
{
public:
    SoundMenu() { setTitle(tr("Klang wählen")); }
};
} // namespace tonwerkui
