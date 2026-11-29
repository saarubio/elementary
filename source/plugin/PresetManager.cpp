#include "plugin/PresetManager.h"

#include "core/Choices.h"
#include "core/ParameterIds.h"
#include "core/PatternBank.h"
#include "core/StateSerializer.h"

namespace elementary
{
namespace
{

const juce::Identifier presetFileProperty{"preset.file"}; // saved with the project, like the view
const juce::Identifier parameterType{"PARAM"};
const juce::Identifier idProperty{"id"};
const juce::Identifier valueProperty{"value"};

// Values are compared at this resolution: finer than any knob shows, coarser than float noise.
juce::String quantised(float normalised)
{
    return juce::String(juce::roundToInt(normalised * 100000.0f));
}

juce::String patternsText(const patterns::PatternBank& bank)
{
    juce::String text;
    for (int g = 0; g < patterns::PatternBank::numGenres; ++g)
        for (int s = 0; s < patterns::PatternBank::numSlots; ++s)
            text << bank.toText(g, s) << "|";
    return text;
}

} // namespace

PresetManager::PresetManager(PluginProcessor& processorToUse, presets::PresetLibrary libraryToUse)
    : processor(processorToUse)
    , library(std::move(libraryToUse))
{
    // A project that remembers a preset: compare against the file as it is on disk now.
    if (const auto file = current(); file != juce::File())
    {
        const auto saved = presets::PresetLibrary::read(file);
        const auto parameters =
            saved ? state::unwrap(*saved, PluginProcessor::parametersType) : std::optional<juce::ValueTree>();
        baseline = parameters ? fingerprintOf(*parameters) : juce::String("missing");
    }
}

juce::String PresetManager::element() const
{
    const auto* choice = processor.getParameters().getParameter(ids::element);
    const int index = juce::roundToInt(choice->convertFrom0to1(choice->getValue()));
    return choices::elementNames[juce::jlimit(0, choices::elementNames.size() - 1, index)];
}

juce::File PresetManager::current() const
{
    const auto path = processor.getParameters().state.getProperty(presetFileProperty).toString();
    return juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
}

juce::String PresetManager::currentName() const
{
    const auto file = current();
    return file == juce::File() ? juce::String() : presets::PresetLibrary::nameOf(file);
}

bool PresetManager::skipped(const juce::String& parameterId) const
{
    return parameterId == ids::internalTempo; // the standalone app's clock is not part of a sound
}

juce::String PresetManager::fingerprintNow() const
{
    juce::String text;
    for (auto* parameter : processor.getParameters().processor.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter);
            withId != nullptr && !skipped(withId->getParameterID()))
            text << quantised(withId->getValue()) << ",";
    return text + patternsText(processor.getPatternBank());
}

juce::String PresetManager::fingerprintOf(const juce::ValueTree& parameters) const
{
    juce::String text;
    for (auto* parameter : processor.getParameters().processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
            ranged != nullptr && !skipped(ranged->getParameterID()))
        {
            const auto saved = parameters.getChildWithProperty(idProperty, ranged->getParameterID());
            const float normalised =
                saved.isValid() ? ranged->convertTo0to1(static_cast<float>(saved.getProperty(valueProperty)))
                                : ranged->getDefaultValue();
            text << quantised(normalised) << ",";
        }
    patterns::PatternBank bank;
    bank.readFrom(parameters);
    return text + patternsText(bank);
}

bool PresetManager::isChanged() const
{
    return current() != juce::File() && fingerprintNow() != baseline;
}

void PresetManager::apply(const juce::ValueTree& parameters)
{
    // Each parameter as one gesture: the host hears it like a knob turned by hand. A parameter
    // the preset predates gets its default, which is what that older version played.
    for (auto* parameter : processor.getParameters().processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
            ranged != nullptr && !skipped(ranged->getParameterID()))
        {
            const auto saved = parameters.getChildWithProperty(idProperty, ranged->getParameterID());
            const float normalised =
                saved.isValid() ? ranged->convertTo0to1(static_cast<float>(saved.getProperty(valueProperty)))
                                : ranged->getDefaultValue();
            if (std::abs(normalised - ranged->getValue()) > 1.0e-7f)
            {
                ranged->beginChangeGesture();
                ranged->setValueNotifyingHost(normalised);
                ranged->endChangeGesture();
            }
        }
    processor.getPatternBank().readFrom(parameters);
    processor.patternsEdited();
}

void PresetManager::setCurrent(const juce::File& file, const juce::String& fingerprint)
{
    processor.getParameters().state.setProperty(
        presetFileProperty, file == juce::File() ? juce::String() : file.getFullPathName(), nullptr);
    baseline = fingerprint;
}

bool PresetManager::load(const juce::File& file)
{
    const auto saved = presets::PresetLibrary::read(file);
    if (!saved)
        return false;
    const auto parameters = state::unwrap(*saved, PluginProcessor::parametersType);
    if (!parameters)
        return false;
    apply(*parameters);
    setCurrent(file, fingerprintOf(*parameters));
    return true;
}

juce::ValueTree PresetManager::initialSound() const
{
    // The default sound of the element you are on: every parameter at its default, except the
    // header's choices, element and genre, which stay as they are. An element whose starting
    // sound differs from the defaults (Acid, Lead and Pad, from v1.2) adds its values here.
    juce::ValueTree sound(PluginProcessor::parametersType);
    for (const auto* id : {ids::element, ids::genre})
    {
        const auto* choice = processor.getParameters().getParameter(id);
        juce::ValueTree value(parameterType);
        value.setProperty(idProperty, id, nullptr);
        value.setProperty(valueProperty, choice->convertFrom0to1(choice->getValue()), nullptr);
        sound.appendChild(value, nullptr);
    }
    return sound;
}

void PresetManager::loadInit()
{
    apply(initialSound());
    setCurrent({}, {});
}

bool PresetManager::step(int direction)
{
    const auto files = list();
    if (files.isEmpty())
        return false;
    const int at = files.indexOf(current());
    const int count = files.size();
    const int next = at < 0 ? (direction > 0 ? 0 : count - 1) : ((at + direction) % count + count) % count;
    return load(files[next]);
}

bool PresetManager::save()
{
    const auto file = current();
    return file != juce::File() && saveAs(presets::PresetLibrary::nameOf(file));
}

bool PresetManager::saveAs(const juce::String& name)
{
    if (presets::PresetLibrary::cleanName(name).isEmpty())
        return false;
    auto parameters = processor.getParameters().copyState();
    processor.getPatternBank().writeTo(parameters);
    // The window's own settings and the preset link stay with the project, not the sound.
    for (int i = parameters.getNumProperties(); --i >= 0;)
        if (const auto key = parameters.getPropertyName(i).toString();
            key.startsWith("ui.") || key.startsWith("preset."))
            parameters.removeProperty(parameters.getPropertyName(i), nullptr);
    if (auto tempo = parameters.getChildWithProperty(idProperty, ids::internalTempo); tempo.isValid())
        parameters.removeChild(tempo, nullptr);

    const auto file = fileFor(name);
    if (!library.save(file, state::wrap(parameters)))
        return false;
    setCurrent(file, fingerprintOf(parameters));
    return true;
}

bool PresetManager::removeCurrent()
{
    if (!presets::PresetLibrary::remove(current()))
        return false;
    setCurrent({}, {});
    return true;
}

} // namespace elementary
