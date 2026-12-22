#include "Keyboard.h"

#include "Language.h"

namespace tonwerkui
{
#if JUCE_IOS
/** DirectTouch.mm: `element` is the handler's UIAccessibilityElement. */
void allowDirectTouch(void* element);
#endif

namespace
{
class KeyboardHandler : public juce::AccessibilityHandler
{
public:
    explicit KeyboardHandler(juce::Component& keyboard)
        : juce::AccessibilityHandler(keyboard, juce::AccessibilityRole::group)
    {
#if JUCE_IOS
        allowDirectTouch(getNativeImplementation());
#endif
    }

    // Asked each time, since the app's keyboard outlives a change of the language.
    juce::String getTitle() const override { return tr("Klaviatur"); }

    /**
     * The app cuts an editor off above its own keyboard and puts a larger one there; the hidden one must not lie under
     * it for VoiceOver.
     */
    juce::AccessibleState getCurrentState() const override
    {
        const auto& keyboard = getComponent();
        const auto centre = keyboard.getLocalBounds().getCentre();
        for (auto* parent = keyboard.getParentComponent(); parent != nullptr; parent = parent->getParentComponent())
            if (! parent->getLocalBounds().contains(parent->getLocalPoint(&keyboard, centre)))
                return juce::AccessibleState().withIgnored();
        return juce::AccessibilityHandler::getCurrentState();
    }
};
} // namespace

std::unique_ptr<juce::AccessibilityHandler> Keyboard::createAccessibilityHandler()
{
    return std::make_unique<KeyboardHandler>(*this);
}
} // namespace tonwerkui
