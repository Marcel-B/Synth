#include "AdditiveProcessor.h"
#include "BassProcessor.h"
#include "DxProcessor.h"
#include "ExpanderProcessor.h"
#include "GranularProcessor.h"
#include "GrooveProcessor.h"
#include "DrumsProcessor.h"
#include "NeuroProcessor.h"
#include "PdProcessor.h"
#include "PhysicalProcessor.h"
#include "PluginProcessor.h"
#include "SamplerProcessor.h"
#include "DistortionProcessor.h"
#include "RobovoxProcessor.h"
#include "WobbleProcessor.h"
#include "TapeProcessor.h"
#include "FreezeProcessor.h"
#include "VocoderProcessor.h"
#include "DelayProcessor.h"
#include "ChorusProcessor.h"
#include "GlueProcessor.h"
#include "ShimmerProcessor.h"
#include "FilterProcessor.h"
#include "StutterProcessor.h"
#include "MultibandProcessor.h"
#include "ZoneProcessor.h"
#include "ScopeProcessor.h"
#include "RumbleProcessor.h"
#include "ReverbProcessor.h"
#include "PumpProcessor.h"
#include "SpreadProcessor.h"
#include "ArpProcessor.h"
#include "LfoProcessor.h"
#include "GlitchProcessor.h"
#include "English.h"
#include "Keyboard.h"
#include "Language.h"
#include "Platform.h"
#include "Spoken.h"
#include "WavetableProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <regex>
#include <memory>
#include <set>
#include <vector>

namespace
{
using tonwerkui::Language;

/** Speaks `language` while it lives, then the one before. */
struct Speaking
{
    explicit Speaking(Language language) : before(tonwerkui::language()) { tonwerkui::forceLanguage(language); }
    ~Speaking() { tonwerkui::forceLanguage(before); }
    Language before;
};

/** German's own letters: an English text with one of them was missed. */
bool looksGerman(const juce::String& text) { return text.containsAnyOf(juce::String::fromUTF8("äöüÄÖÜß")); }

/** Every text the components under `root` show: labels, buttons, menu entries, tooltips. */
void collectTexts(juce::Component& root, juce::StringArray& texts)
{
    if (auto* label = dynamic_cast<juce::Label*>(&root))
        texts.add(label->getText());
    if (auto* button = dynamic_cast<juce::Button*>(&root))
        texts.add(button->getButtonText());
    if (auto* box = dynamic_cast<juce::ComboBox*>(&root))
    {
        texts.add(box->getTextWhenNothingSelected());
        for (int i = 0; i < box->getNumItems(); ++i)
            texts.add(box->getItemText(i));
    }
    if (auto* tip = dynamic_cast<juce::TooltipClient*>(&root))
        texts.add(tip->getTooltip());
    for (auto* child : root.getChildren())
        collectTexts(*child, texts);
}

/** The knobs, menus and buttons under `root` that a screen reader reaches, but those inside a knob or menu. */
void collectControls(juce::Component& root, std::vector<juce::Component*>& controls)
{
    for (auto* child : root.getChildren())
    {
        if (! child->isVisible() || ! child->isAccessible())
            continue;
        if (dynamic_cast<juce::Slider*>(child) != nullptr || dynamic_cast<juce::ComboBox*>(child) != nullptr
            || dynamic_cast<juce::Button*>(child) != nullptr)
            controls.push_back(child);
        else
            collectControls(*child, controls);
    }
}

juce::MidiKeyboardComponent* findKeyboard(juce::Component& root)
{
    if (auto* keyboard = dynamic_cast<juce::MidiKeyboardComponent*>(&root))
        return keyboard;
    for (auto* child : root.getChildren())
        if (auto* found = findKeyboard(*child))
            return found;
    return nullptr;
}

using Make = std::function<std::unique_ptr<juce::AudioProcessor>()>;

/** The plugins whose texts are translated; each new one joins the list. */
std::vector<std::pair<const char*, Make>> plugins()
{
    return {
        { "Tonwerk Wavetable", [] { return std::make_unique<tonwerkwave::WavetableProcessor>(); } },
        { "Tonwerk Additiv", [] { return std::make_unique<tonwerkadd::AdditiveProcessor>(); } },
        { "Tonwerk Bass", [] { return std::make_unique<tonwerkbass::BassProcessor>(); } },
        { "Tonwerk DX", [] { return std::make_unique<tonwerkdx::DxProcessor>(); } },
        { "Tonwerk Expander", [] { return std::make_unique<tonwerkexpander::ExpanderProcessor>(); } },
        { "Tonwerk Granular", [] { return std::make_unique<tonwerkgrain::GranularProcessor>(); } },
        { "Tonwerk Groovebox", [] { return std::make_unique<tonwerkgroove::GrooveProcessor>(); } },
        { "Tonwerk Drums", [] { return std::make_unique<tonwerkdrums::DrumsProcessor>(); } },
        { "Tonwerk Neuro", [] { return std::make_unique<tonwerkneuro::NeuroProcessor>(); } },
        { "Tonwerk PD", [] { return std::make_unique<tonwerkpd::PdProcessor>(); } },
        { "Tonwerk Physical", [] { return std::make_unique<tonwerkphys::PhysicalProcessor>(); } },
        { "Tonwerk Sampler", [] { return std::make_unique<tonwerksampler::SamplerProcessor>(); } },
        { "Tonwerk Synth", [] { return std::make_unique<tonwerk::TonwerkSynthProcessor>(tonwerk::Edition::combined); } },
        { "Tonwerk Distortion", [] { return std::make_unique<tonwerkdistortion::DistortionProcessor>(); } },
        { "Tonwerk Robovox", [] { return std::make_unique<tonwerkrobovox::RobovoxProcessor>(); } },
        { "Tonwerk Wobble", [] { return std::make_unique<tonwerkwobble::WobbleProcessor>(); } },
        { "Tonwerk Tape", [] { return std::make_unique<tonwerktape::TapeProcessor>(); } },
        { "Tonwerk Freeze", [] { return std::make_unique<tonwerkfreeze::FreezeProcessor>(); } },
        { "Tonwerk Vocoder", [] { return std::make_unique<tonwerkvocoder::VocoderProcessor>(); } },
        { "Tonwerk Delay", [] { return std::make_unique<tonwerkdelay::DelayProcessor>(); } },
        { "Tonwerk Chorus", [] { return std::make_unique<tonwerkchorus::ChorusProcessor>(); } },
        { "Tonwerk Glue", [] { return std::make_unique<tonwerkglue::GlueProcessor>(); } },
        { "Tonwerk Shimmer", [] { return std::make_unique<tonwerkshimmer::ShimmerProcessor>(); } },
        { "Tonwerk Filter", [] { return std::make_unique<tonwerkfilter::FilterProcessor>(); } },
        { "Tonwerk Stutter", [] { return std::make_unique<tonwerkstutter::StutterProcessor>(); } },
        { "Tonwerk Multiband", [] { return std::make_unique<tonwerkmultiband::MultibandProcessor>(); } },
        { "Tonwerk Zone", [] { return std::make_unique<tonwerkzone::ZoneProcessor>(); } },
        { "Tonwerk Scope", [] { return std::make_unique<tonwerkscope::ScopeProcessor>(); } },
        { "Tonwerk Rumble", [] { return std::make_unique<tonwerkrumble::RumbleProcessor>(); } },
        { "Tonwerk Reverb", [] { return std::make_unique<tonwerkreverb::ReverbProcessor>(); } },
        { "Tonwerk Pump", [] { return std::make_unique<tonwerkpump::PumpProcessor>(); } },
        { "Tonwerk Spread", [] { return std::make_unique<tonwerkspread::SpreadProcessor>(); } },
        { "Tonwerk Arp", [] { return std::make_unique<tonwerkarp::ArpProcessor>(); } },
        { "Tonwerk LFO", [] { return std::make_unique<tonwerklfo::LfoProcessor>(); } },
        { "Chrome Glitch", [] { return std::make_unique<chromeglitch::ChromeGlitchProcessor>(); } },
    };
}
} // namespace

class LanguageTests : public juce::UnitTest
{
public:
    LanguageTests() : juce::UnitTest("Language", "Language") {}

    /** Every control a screen reader reaches in `editor` has a name of its own and is one stop. */
    void checkNames(juce::Component& editor, const juce::String& where)
    {
        std::vector<juce::Component*> controls;
        collectControls(editor, controls);
        std::set<juce::String> names;
        for (auto* control : controls)
        {
            auto name = control->getTitle();
            if (auto* button = dynamic_cast<juce::Button*>(control); button != nullptr && name.isEmpty())
                name = button->getButtonText();
            expect(name.containsAnyOf("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"),
                   where + "a control without a name, \"" + name + "\", " + control->getBounds().toString() + " in "
                       + control->getParentComponent()->getBounds().toString());
            expect(name.isEmpty() || names.insert(name).second, where + "two controls called " + name);
            if (dynamic_cast<juce::Slider*>(control) != nullptr)
                for (auto* child : control->getChildren())
                    expect(! child->isAccessible(), where + name + " has its value as a stop of its own");
        }
    }

    void runTest() override
    {
        beginTest("The table names each German text once");
        {
            std::set<std::string> seen;
            for (const auto& entry : tonwerkui::english::entries())
                expect(seen.insert(entry.german).second, juce::String::fromUTF8(entry.german) + " twice");
        }

        beginTest("German stays as written, English comes from the table");
        {
            {
                Speaking german(Language::german);
                expectEquals(tonwerkui::tr("Lernen abbrechen"), juce::String("Lernen abbrechen"));
                expectEquals(tonwerkui::retranslate("Cancel learning"), juce::String("Lernen abbrechen"));
            }
            Speaking english(Language::english);
            expectEquals(tonwerkui::tr("Lernen abbrechen"), juce::String("Cancel learning"));
            expectEquals(tonwerkui::retranslate("Lernen abbrechen"), juce::String("Cancel learning"));
            expectEquals(tonwerkui::retranslate("Cancel learning"), juce::String("Cancel learning"));
        }

        beginTest("Every text the sources hand to tr() has its English");
        {
            // Texts on paths no test walks (a failed file, a message) are found here, by reading the code.
            std::set<std::string> known;
            for (const auto& entry : tonwerkui::english::entries())
                known.insert(entry.german);
            const std::regex call(R"re(\btr\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+)\))re");
            const std::regex piece(R"re("((?:[^"\\]|\\.)*)")re");
            const juce::File root(TONWERK_SOURCE_DIR);
            int calls = 0;
            for (const auto& file : root.findChildFiles(juce::File::findFiles, true, "*.cpp;*.h"))
            {
                const auto path = file.getRelativePathFrom(root).replaceCharacter('\\', '/');
                if (path.startsWith("build") || path.startsWith("esp32-wavetable") || path.startsWith("tests/")
                    || path.startsWith("common/Language"))
                    continue;
                const auto code = file.loadFileAsString().toStdString();
                for (std::sregex_iterator it(code.begin(), code.end(), call), end; it != end; ++it)
                {
                    std::string text;
                    const auto literals = (*it)[1].str();
                    for (std::sregex_iterator p(literals.begin(), literals.end(), piece), e; p != e; ++p)
                        text += (*p)[1].str();
                    ++calls;
                    expect(text.empty() || known.count(text) > 0,
                           path + ": no English for \"" + juce::String::fromUTF8(text.c_str()) + "\"");
                }
            }
            expect(calls > 100);
        }

        for (const auto& [plugin, make] : plugins())
        {
            beginTest(juce::String("Every text of ") + plugin + " in English");
            // Ids are what projects keep: no language may touch them.
            juce::StringArray germanIds;
            {
                Speaking german(Language::german);
                const auto inGerman = make();
                for (auto* parameter : inGerman->getParameters())
                    if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter))
                        germanIds.add(withId->getParameterID());
            }
            Speaking english(Language::english);
            tonwerkui::clearUntranslated();
            auto processor = make();
            juce::StringArray texts;
            juce::StringArray englishIds;
            for (auto* parameter : processor->getParameters())
                if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter))
                    englishIds.add(withId->getParameterID());
            expect(englishIds == germanIds, juce::String(plugin) + ": parameter ids differ between the languages");
            for (auto* parameter : processor->getParameters())
            {
                texts.add(parameter->getName(100));
                texts.addArray(parameter->getAllValueStrings());
                texts.add(parameter->getText(parameter->getValue(), 100));
            }
            {
                std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
                juce::Image image(juce::Image::RGB, editor->getWidth(), editor->getHeight(), true);
                juce::Graphics g(image);
                editor->paintEntireComponent(g, false);
                collectTexts(*editor, texts);
                if (const auto dir = juce::SystemStats::getEnvironmentVariable("TONWERK_EDITOR_PNG_DIR", {});
                    dir.isNotEmpty())
                {
                    juce::FileOutputStream out(juce::File(dir).getChildFile(juce::String(plugin) + " English.png"));
                    if (out.openedOk() && out.setPosition(0) && out.truncate().wasOk())
                        juce::PNGImageFormat().writeImageToStream(image, out);
                }
            }
            // Sound names stay as they are: projects and Tonwerk Rig find sounds by them.
            juce::StringArray programs;
            for (int i = 0; i < processor->getNumPrograms(); ++i)
                programs.add(processor->getProgramName(i));
            for (const auto& missing : tonwerkui::untranslated())
                expect(false, juce::String(plugin) + ": no English for \"" + juce::String::fromUTF8(missing.c_str()) + "\"");
            for (const auto& text : texts)
                if (! programs.contains(text))
                {
                    expect(! looksGerman(text), juce::String(plugin) + ": still German: " + text);
                    const auto word = tonwerkui::germanWordIn(text);
                    expect(word.isEmpty(), juce::String(plugin) + ": \"" + word + "\" untranslated in " + text);
                }
        }

        beginTest("Every editor's keyboard has a name for screen readers, unless it is cut off");
        int keyboards = 0;
        for (const auto& [plugin, make] : plugins())
        {
            const auto processor = make();
            if (! processor->hasEditor())
                continue;
            std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
            auto* found = findKeyboard(*editor);
            if (found == nullptr)
                continue;
            ++keyboards;
            auto* keyboard = dynamic_cast<tonwerkui::Keyboard*>(found);
            expect(keyboard != nullptr, juce::String(plugin) + ": a keyboard VoiceOver does not find");
            if (keyboard == nullptr)
                continue;
            const auto handler = keyboard->createAccessibilityHandler();
            expectEquals(handler->getTitle(), tonwerkui::tr("Klaviatur"));
            expect(! handler->isIgnored(), juce::String(plugin) + ": its keyboard is hidden");
            // As the app shows it: only what lies above the keyboard.
            juce::Component window;
            const auto top = editor->getLocalArea(keyboard, keyboard->getLocalBounds()).getY();
            window.setSize(editor->getWidth(), top);
            window.addAndMakeVisible(*editor);
            expect(handler->isIgnored(), juce::String(plugin) + ": its cut off keyboard is still there");
        }
        expect(keyboards >= 11, "only " + juce::String(keyboards) + " keyboards found");

        beginTest("Every control has a name for screen readers, no two the same, and is one stop");
        for (const auto& [plugin, make] : plugins())
            for (const bool compact : { false, true })
            {
                const auto processor = make();
                if (! processor->hasEditor())
                    continue;
                std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditor());
                if (auto* frame = dynamic_cast<tonwerkui::HostFrame*>(editor.get()); frame != nullptr && compact)
                    frame->setCompact(true);
                const auto where = juce::String(plugin) + (compact ? " (compact)" : "") + ": ";
                checkNames(*editor, where);
                // The pages behind the other tabs.
                std::vector<juce::Component*> controls;
                collectControls(*editor, controls);
                for (auto* control : controls)
                    if (auto* tab = dynamic_cast<juce::Button*>(control);
                        compact && tab != nullptr && tab->getRadioGroupId() == 1 && tab->onClick)
                    {
                        tab->onClick();
                        checkNames(*editor, where + tab->getButtonText() + ": ");
                    }
            }

        beginTest("A swipe moves a slider a fiftieth of its travel, wherever it stands");
        {
            tonwerkui::SpokenSlider cutoff;
            cutoff.setNormalisableRange({ 20.0, 20000.0, 1.0, 0.25 });
            cutoff.setValue(20.0);
            const auto handler = cutoff.createAccessibilityHandler();
            auto* value = handler->getValueInterface();
            int swipes = 0;
            for (double before = -1.0; cutoff.getValue() > before && swipes < 1000; ++swipes)
            {
                before = cutoff.getValue();
                value->setValue(std::min(before + value->getRange().getInterval(), value->getRange().getMaximumValue()));
            }
            expectEquals(cutoff.getValue(), 20000.0);
            expect(swipes >= 40 && swipes <= 60, juce::String(swipes) + " swipes from end to end");
            tonwerkui::SpokenSlider few;
            few.setRange(0.0, 7.0, 1.0);
            expectEquals(few.createAccessibilityHandler()->getValueInterface()->getRange().getInterval(), 1.0);
        }

        for (const auto& [plugin, make] : plugins())
        {
            beginTest(juce::String("In the app on the iPad ") + plugin + " leaves its header to the app's bar");
            // The bar has name and sounds for every plugin alike (Marcel, 2026-11-19). Tonwerk Synth keeps its
            // header for the switch between its engines.
            const auto processor = make();
            if (! processor->hasEditor())
                continue;
            std::unique_ptr<juce::AudioProcessorEditor> with(processor->createEditor());
            tonwerkui::editorsHaveHeader() = false;
            std::unique_ptr<juce::AudioProcessorEditor> without(processor->createEditor());
            tonwerkui::editorsHaveHeader() = true;
            const bool keeps = juce::String(plugin) == "Tonwerk Synth";
            expectEquals(without->getWidth(), with->getWidth());
            // Chrome Glitch has a look and a header of its own, Tonwerk Scope's editor a least height.
            if (keeps)
                expectEquals(without->getHeight(), with->getHeight());
            else if (juce::String(plugin) == "Tonwerk Scope")
                expect(without->getHeight() <= with->getHeight());
            else if (juce::String(plugin) == "Chrome Glitch")
                expectLessThan(without->getHeight(), with->getHeight() - 30);
            else
                expectEquals(without->getHeight(), with->getHeight() - tonwerkui::kHeader);
        }

        for (const auto& [plugin, make] : plugins())
        {
            beginTest(juce::String("In a host ") + plugin + " has the bar above its editor and keeps its size when zoomed");
            // The bar has the name and the sounds (Marcel, 2026-11-20), so the editor leaves its header out as in the
            // iPad app; Tonwerk DX and Expander keep their one button there.
            const auto processor = make();
            if (! processor->hasEditor())
                continue;
            tonwerkui::editorsHaveHeader() = false;
            std::unique_ptr<juce::AudioProcessorEditor> bare(processor->createEditor());
            tonwerkui::editorsHaveHeader() = true;
            tonwerkui::pluginBarForced() = true;
            std::unique_ptr<juce::AudioProcessorEditor> created(processor->createEditor());
            tonwerkui::pluginBarForced() = false;
            tonwerkui::editorsHaveHeader() = true;
            tonwerkui::soundFilesInHeader() = true;
            auto* frame = dynamic_cast<tonwerkui::HostFrame*>(created.get());
            expect(frame != nullptr && frame->pluginBar() != nullptr);
            if (frame == nullptr || frame->pluginBar() == nullptr)
                continue;
            auto* inner = frame->editor();
            const juce::String shown(plugin);
            expectEquals(inner->getWidth(), bare->getWidth());
            expectEquals(inner->getHeight(), bare->getHeight());
            expectEquals(frame->getWidth(), inner->getWidth());
            expectEquals(frame->getHeight(), inner->getHeight() + tonwerkui::PluginBar::kHeight);
            const bool keepsButton = shown == "Tonwerk DX" || shown == "Tonwerk Expander";
            expectEquals(frame->pluginBar()->actionCount(), keepsButton ? 1 : 0);

            // Logic zooms an AUv3's window when it is dragged: the editor is scaled whole, never laid out again
            // (Marcel's video: panels cut off). Tonwerk Scope's editor is made to be resized.
            if (inner->isResizable())
                continue;
            const int width = inner->getWidth(), height = inner->getHeight();
            frame->setSize(width * 7 / 10, frame->getHeight() * 7 / 10);
            expectEquals(inner->getWidth(), width);
            expectEquals(inner->getHeight(), height);
            expectWithinAbsoluteError(inner->getTransform().mat00, 0.7f, 0.01f);
            expectWithinAbsoluteError(inner->getTransform().mat11, 0.7f, 0.01f);
            frame->setSize(width * 3 / 2, frame->getHeight());
            expectEquals(inner->getWidth(), width);
            expectEquals(inner->getHeight(), height);
        }

        for (const auto& [plugin, make] : plugins())
        {
            beginTest(juce::String("An AUv3 host can name every parameter of ") + plugin);
            // AUv3 identifiers are joined with dots into key paths; a dotted one kept Tonwerk Analog, FM and Synth from
            // loading on the iPad. Only those three map their ids (hostParameterId); every other plugin's ids must be
            // plain already, and no two may meet after the mapping.
            const bool maps = juce::String(plugin) == "Tonwerk Synth";
            const auto processor = make();
            juce::StringArray seen;
            for (auto* parameter : processor->getParameters())
                if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter))
                {
                    const auto id = maps ? tonwerk::hostParameterId(withId->paramID) : withId->paramID;
                    expect(id.isNotEmpty() && id.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"),
                           juce::String(plugin) + ": no AUv3 identifier: " + id);
                    expect(! seen.contains(id), juce::String(plugin) + ": AUv3 identifier twice: " + id);
                    seen.add(id);
                }
        }
    }
};

static LanguageTests languageTests;
