#import <UIKit/UIKit.h>

namespace tonwerkui
{
void allowDirectTouch(void* element);

/**
 * JUCE's element answers `accessibilityTraits` with its role's traits joined with the ones set on it, so a trait JUCE
 * does not know is set here and needs no change to JUCE.
 */
void allowDirectTouch(void* element)
{
    auto* accessible = static_cast<UIAccessibilityElement*>(element);
    accessible.accessibilityTraits = UIAccessibilityTraitAllowsDirectInteraction;
}
} // namespace tonwerkui
