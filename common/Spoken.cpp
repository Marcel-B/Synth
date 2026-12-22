#include "Spoken.h"

#include <algorithm>
#include <cmath>

namespace tonwerkui
{
void nameForReaders(juce::Component& control, const juce::String& name, juce::Label* shown)
{
    control.setTitle(name);
    if (shown != nullptr)
        shown->setAccessible(false);
}

juce::String spokenName(const juce::String& control, const juce::String& panel)
{
    return panel.isEmpty() || panel.equalsIgnoreCase(control) ? control : control + ", " + panel;
}

namespace
{
class SliderValue : public juce::AccessibilityValueInterface
{
public:
    explicit SliderValue(juce::Slider& s) : slider(s) {}

    bool isReadOnly() const override { return false; }
    double getCurrentValue() const override { return slider.getValue(); }
    juce::String getCurrentValueAsString() const override { return slider.getTextFromValue(slider.getValue()); }
    void setValueAsString(const juce::String& text) override { setValue(slider.getValueFromText(text)); }
    void setValue(double value) override
    {
        const juce::Slider::ScopedDragNotification drag(slider);
        slider.setValue(value, juce::sendNotificationSync);
    }

    /** The step is asked for at every swipe, so it can be the one that fits where the slider stands. */
    AccessibleValueRange getRange() const override
    {
        const double least = slider.getMinimum(), most = slider.getMaximum();
        const double at = slider.valueToProportionOfLength(slider.getValue());
        const double from = std::min(at, 1.0 - 1.0 / SpokenSlider::kSteps);
        double step = slider.proportionOfLengthToValue(from + 1.0 / SpokenSlider::kSteps) - slider.proportionOfLengthToValue(from);
        if (const double interval = slider.getInterval(); interval > 0.0)
            step = std::max(1.0, std::round(step / interval)) * interval;
        return { { least, most }, step };
    }

private:
    juce::Slider& slider;
};

class SliderHandler : public juce::AccessibilityHandler
{
public:
    explicit SliderHandler(juce::Slider& s)
        : juce::AccessibilityHandler(s, juce::AccessibilityRole::slider, {}, Interfaces { std::make_unique<SliderValue>(s) }),
          slider(s)
    {
    }
    juce::String getHelp() const override { return slider.getTooltip(); }

private:
    juce::Slider& slider;
};
} // namespace

std::unique_ptr<juce::AccessibilityHandler> SpokenSlider::createAccessibilityHandler()
{
    return std::make_unique<SliderHandler>(*this);
}

void SpokenSlider::childrenChanged()
{
    juce::Slider::childrenChanged();
    // The value box, which the slider makes anew with every look and feel.
    for (auto* child : getChildren())
        if (auto* box = dynamic_cast<juce::Label*>(child))
            box->setAccessible(false);
}
} // namespace tonwerkui
