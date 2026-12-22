#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace tonwerkui
{
/**
 * The on-screen keyboard, with a name for screen readers. On the iPad and iPhone it is also a direct touch area: a
 * finger plays it at once while VoiceOver runs (a blind user's wish, 2026-12-22). JUCE names no keyboard, which hides
 * it from VoiceOver altogether, and has no role that lets touches through.
 */
class Keyboard : public juce::MidiKeyboardComponent
{
public:
    using juce::MidiKeyboardComponent::MidiKeyboardComponent;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
};
} // namespace tonwerkui
