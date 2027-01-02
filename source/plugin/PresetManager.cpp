#include "plugin/PresetManager.h"

#include "core/Choices.h"
#include "core/FactorModel.h"
#include "core/Levels.h"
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
const juce::Identifier memoryType{"ElementMemory"}; // v1.2: each element's sound, kept in the project
const juce::Identifier elementProperty{"element"};

void addValue(juce::ValueTree& sound, const char* id, float plain)
{
    juce::ValueTree value(parameterType);
    value.setProperty(idProperty, id, nullptr);
    value.setProperty(valueProperty, plain, nullptr);
    sound.appendChild(value, nullptr);
}

// Values are compared at this resolution: finer than any knob shows, coarser than float noise.
juce::String quantised(float normalised)
{
    return juce::String(juce::roundToInt(normalised * 100000.0f));
}

juce::String patternsText(const patterns::PatternBank& bank)
{
    juce::String text;
    for (int e = 0; e < patterns::PatternBank::numElements; ++e)
        for (int g = 0; g < patterns::PatternBank::numGenres; ++g)
            for (int s = 0; s < patterns::PatternBank::numSlots; ++s)
                text << bank.toText(e, g, s) << "|";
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

bool PresetManager::skipped(const juce::String& parameterId, bool withKick) const
{
    // The standalone app's clock is not part of a sound; the kick only when it was saved with it.
    return parameterId == ids::internalTempo || (!withKick && parameterId.startsWith("kick."));
}

namespace
{
bool hasKick(const juce::ValueTree& parameters)
{
    return parameters.getChildWithProperty(idProperty, ids::kickSnap).isValid(); // v1.8: a Kick preset
}
} // namespace

bool PresetManager::kickElement() const
{
    return currentElement() == choices::Element::kick; // v1.8: only the Kick element saves the kick
}

juce::String PresetManager::fingerprintNow() const
{
    juce::String text;
    for (auto* parameter : processor.getParameters().processor.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter);
            withId != nullptr && !skipped(withId->getParameterID(), baselineWithKick))
            text << quantised(withId->getValue()) << ",";
    return text + patternsText(processor.getPatternBank());
}

juce::String PresetManager::fingerprintOf(const juce::ValueTree& parameters) const
{
    const bool withKick = hasKick(parameters);
    juce::String text;
    for (auto* parameter : processor.getParameters().processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
            ranged != nullptr && !skipped(ranged->getParameterID(), withKick))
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

void PresetManager::apply(const juce::ValueTree& parameters, bool withPatterns)
{
    // Each parameter as one gesture: the host hears it like a knob turned by hand. A parameter
    // the preset predates gets its default, which is what that older version played; but the
    // kick, when the preset has none, stays as it is (rc.6).
    const bool withKick = hasKick(parameters);
    for (auto* parameter : processor.getParameters().processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
            ranged != nullptr && !skipped(ranged->getParameterID(), withKick))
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
    if (withPatterns)
    {
        processor.getPatternBank().readFrom(parameters);
        processor.patternsEdited();
    }
}

void PresetManager::setCurrent(const juce::File& file, const juce::String& fingerprint, bool withKick)
{
    baselineWithKick = withKick;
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
    setCurrent(file, fingerprintOf(*parameters), hasKick(*parameters));
    return true;
}

juce::ValueTree PresetManager::initialSound() const
{
    const auto* choice = processor.getParameters().getParameter(ids::element);
    return initialSound(
        static_cast<choices::Element>(juce::roundToInt(choice->convertFrom0to1(choice->getValue()))));
}

juce::ValueTree PresetManager::initialSound(choices::Element element) const
{
    // The element's starting sound: every parameter at its default, except the header's choices
    // (the element, and the genre as it is now) and what the element changes.
    juce::ValueTree sound(PluginProcessor::parametersType);
    addValue(sound, ids::element, static_cast<float>(element));
    const auto* genre = processor.getParameters().getParameter(ids::genre);
    addValue(sound, ids::genre, genre->convertFrom0to1(genre->getValue()));
    if (element == choices::Element::lead || element == choices::Element::pad)
    {
        // rc.7: the FX split and Decay in 16ths are for the bass (on by default); off here.
        addValue(sound, ids::fxSplit, 0.0f);
        addValue(sound, ids::envSync, 0.0f);
    }
    if (element == choices::Element::acid)
    {
        // The 303 recipe: one saw into the Diode 18 filter, mono, no sub; the amp holds while
        // the filter's decay does the talking. The SEQ is on: hold a key and the line plays.
        addValue(sound, ids::osc1Wave, static_cast<float>(choices::OscWave::saw));
        addValue(sound, ids::osc1Level, levels::knobFor(0.85f));
        addValue(sound, ids::osc2Level, 0.0f);
        addValue(sound, ids::subLevel, 0.0f);
        addValue(sound, ids::noiseLevel, 0.0f);
        addValue(sound, ids::filterType, static_cast<float>(choices::FilterType::diode18));
        addValue(sound, ids::filterKeyTrack, 0.3f);
        addValue(sound, ids::filterEnvSustain, 0.0f);
        addValue(sound, ids::shapeAttack, 1.0f);
        addValue(sound, ids::shapeDecay, 900.0f);
        addValue(sound, ids::shapeSustain, 0.65f);
        addValue(sound, ids::driveType, static_cast<float>(choices::DriveType::tube));
        addValue(sound, ids::distType, static_cast<float>(choices::DistType::hardClip)); // rc.4
        addValue(sound, ids::distTone, 0.45f);
        addValue(sound, ids::mobileAmount, 0.0f);
        addValue(sound, ids::playPattern, static_cast<float>(choices::PlayPattern::seqA));
    }
    else if (element == choices::Element::lead)
    {
        // v1.4, the triumph-lead recipe: a saw stack (Saws sets the voices) with Osc 2 an octave
        // up for the layer, an open 24 dB ladder, poly (Saar) with the Expression's glide, a
        // ping-pong delay at a dotted 8th into the hall, Mix as Blend. The SEQ is on: hold a key.
        addValue(sound, ids::osc1Wave, static_cast<float>(choices::OscWave::saw));
        addValue(sound, ids::osc1Level, levels::knobFor(0.8f));
        addValue(sound, ids::osc2Wave, static_cast<float>(choices::OscWave::saw));
        addValue(sound, ids::osc2Octave, 1.0f);
        addValue(sound, ids::osc2Detune, 12.0f);
        addValue(sound, ids::osc2Voices, 3.0f);
        addValue(sound, ids::subLevel, 0.0f);
        addValue(sound, ids::noiseLevel, 0.0f);
        addValue(sound, ids::filterType, static_cast<float>(choices::FilterType::ladder24));
        addValue(sound, ids::filterKeyTrack, 0.5f);
        addValue(sound, ids::voiceMode, static_cast<float>(choices::VoiceMode::poly));
        addValue(sound, ids::voicePolyphony, 8.0f);
        addValue(sound, ids::delayTime, 4.0f); // 1/8. (a dotted 8th, 3/16)
        addValue(sound, ids::delayPingPong, 1.0f);
        addValue(sound, ids::chorusMix, 0.15f);
        addValue(sound, ids::lowMono, 250.0f); // the stack's lows stay mono
        addValue(sound, ids::eqLow, -4.0f);    // and a little lighter, out of the bass's way
        addValue(sound, ids::mobileAmount, 0.0f);
        addValue(sound, ids::playPattern, static_cast<float>(choices::PlayPattern::seqA));
        const float factorsAtStart[] = {60.0f, 50.0f, 55.0f, 40.0f, 45.0f};
        for (int i = 0; i < factors::numFactors; ++i)
            addValue(sound, ids::factor[i], factorsAtStart[i]);
    }
    else if (element == choices::Element::pad)
    {
        // v1.5, the divine-pad recipe: a free-running saw stack (Width sets the voices) with Osc 2 an
        // octave up for the violins and the air, breath noise, a 12 dB low-pass with no envelope,
        // a held amp (Swell times it), the string machine's ensemble, a low cut, a whisper of
        // vibrato, a soft echo into a bright hall with a shimmer. Poly, up to 16 notes. The SEQ is
        // on with "Held": hold a chord and it plays; SEQ B and C rhythm it.
        addValue(sound, ids::osc1Wave, static_cast<float>(choices::OscWave::saw));
        addValue(sound, ids::osc1Level, levels::knobFor(0.75f));
        addValue(sound, ids::osc1PhaseReset, 0.0f);
        addValue(sound, ids::osc2Wave, static_cast<float>(choices::OscWave::saw));
        addValue(sound, ids::osc2Octave, 1.0f);
        addValue(sound, ids::osc2Detune, 10.0f);
        addValue(sound, ids::osc2Width, 0.8f);
        addValue(sound, ids::osc2Voices, 3.0f);
        addValue(sound, ids::osc2PhaseReset, 0.0f);
        addValue(sound, ids::subWave, static_cast<float>(choices::SubWave::triangle)); // rc.2: cellos
        addValue(sound, ids::noiseType, static_cast<float>(choices::NoiseType::pink));
        addValue(sound, ids::noiseHighPass, 2500.0f); // breath, not hiss in the body
        addValue(sound, ids::filterType, static_cast<float>(choices::FilterType::svfLowPass));
        addValue(sound, ids::shapeResonance, 0.1f);
        addValue(sound, ids::shapeEnvAmount, 0.0f);
        addValue(sound, ids::filterKeyTrack, 0.4f);
        addValue(sound, ids::filterDrive, 0.0f);
        addValue(sound, ids::shapeDecay, 1000.0f);
        addValue(sound, ids::shapeSustain, 1.0f);
        addValue(sound, ids::voiceMode, static_cast<float>(choices::VoiceMode::poly));
        addValue(sound, ids::voicePolyphony, 16.0f);
        addValue(sound, ids::vibratoDepth, 4.0f); // very little: the recipe's humanising
        addValue(sound, ids::vibratoRate, 4.8f);
        addValue(sound, ids::vibratoDelay, 350.0f);
        addValue(sound, ids::chorusMode, static_cast<float>(choices::ChorusMode::ensemble));
        addValue(sound, ids::chorusRate, 0.5f);
        addValue(sound, ids::chorusDepth, 0.55f);
        addValue(sound, ids::delayTime, 5.0f); // 1/4
        addValue(sound, ids::delayPingPong, 1.0f);
        addValue(sound, ids::reverbDamping, 0.25f); // bright
        addValue(sound, ids::reverbPreDelay, 40.0f);
        addValue(sound, ids::lowCut, 60.0f); // rc.2: only the rumble (Saar: hardly any bass at 150)
        addValue(sound, ids::lowMono, 250.0f);
        addValue(sound, ids::spaceDuck, 0.0f); // a pad is the bed: its tails never dip
        addValue(sound, ids::mobileAmount, 0.0f);
        addValue(sound, ids::playPattern, static_cast<float>(choices::PlayPattern::seqA));
        const float factorsAtStart[] = {50.0f, 60.0f, 35.0f, 45.0f, 55.0f};
        for (int i = 0; i < factors::numFactors; ++i)
            addValue(sound, ids::factor[i], factorsAtStart[i]);
    }
    return sound;
}

choices::Element PresetManager::currentElement() const
{
    const auto* choice = processor.getParameters().getParameter(ids::element);
    return static_cast<choices::Element>(juce::roundToInt(choice->convertFrom0to1(choice->getValue())));
}

juce::ValueTree PresetManager::captureSound(bool withKick) const
{
    // The sound as a preset holds it, without the patterns (they are kept per element anyway),
    // the window's settings, the preset link, the memory of the other elements and the tempo.
    auto parameters = processor.getParameters().copyState();
    for (int i = parameters.getNumProperties(); --i >= 0;)
        if (const auto key = parameters.getPropertyName(i).toString();
            key.startsWith("ui.") || key.startsWith("preset."))
            parameters.removeProperty(parameters.getPropertyName(i), nullptr);
    for (auto* type : {&memoryType, &patterns::PatternBank::treeType})
        if (auto child = parameters.getChildWithName(*type); child.isValid())
            parameters.removeChild(child, nullptr);
    if (auto tempo = parameters.getChildWithProperty(idProperty, ids::internalTempo); tempo.isValid())
        parameters.removeChild(tempo, nullptr);
    if (!withKick)
        for (int i = parameters.getNumChildren(); --i >= 0;)
            if (parameters.getChild(i).getProperty(idProperty).toString().startsWith("kick."))
                parameters.removeChild(i, nullptr);
    return parameters;
}

void PresetManager::switchElement(choices::Element element)
{
    const auto from = currentElement();
    if (element == from)
        return;
    auto& state = processor.getParameters().state;
    auto memory = state.getOrCreateChildWithName(memoryType, nullptr);

    // Keep where this element was, with its preset link.
    auto leaving = captureSound(false); // the kick is not the element's: it stays as it is
    leaving.setProperty(elementProperty, static_cast<int>(from), nullptr);
    leaving.setProperty(presetFileProperty, current().getFullPathName(), nullptr);
    if (auto old = memory.getChildWithProperty(elementProperty, static_cast<int>(from)); old.isValid())
        memory.removeChild(old, nullptr);
    memory.appendChild(leaving, nullptr);

    // Come back to where the other element was, or start its own sound; the genre stays.
    const auto* genre = processor.getParameters().getParameter(ids::genre);
    const float genreNow = genre->convertFrom0to1(genre->getValue());
    auto arriving = memory.getChildWithProperty(elementProperty, static_cast<int>(element)).createCopy();
    const juce::File file(arriving.isValid() ? arriving.getProperty(presetFileProperty).toString()
                                             : juce::String());
    if (!arriving.isValid())
        arriving = jamLatched(initialSound(element)); // rc.4: first visited in Jam, latched too
    if (auto saved = arriving.getChildWithProperty(idProperty, ids::genre); saved.isValid())
        saved.setProperty(valueProperty, genreNow, nullptr);
    // rc.3, Jam: the element left goes on playing from what it was left as; nobody is in front
    // while the knobs change over, then the arriving one is.
    processor.setJamSound(static_cast<int>(from), leaving);
    processor.setJamFront(-1);
    apply(arriving, false);
    processor.setJamFront(static_cast<int>(element));

    const auto presetFile = juce::File::isAbsolutePath(file.getFullPathName()) ? file : juce::File();
    const auto saved = presets::PresetLibrary::read(presetFile);
    const auto parameters =
        saved ? state::unwrap(*saved, PluginProcessor::parametersType) : std::optional<juce::ValueTree>();
    setCurrent(parameters ? presetFile : juce::File(),
               parameters ? fingerprintOf(*parameters) : juce::String(), parameters && hasKick(*parameters));
    refreshJam(); // v1.8.0-rc.2: the element just left plays along as it was left
}

void PresetManager::refreshJam()
{
    const auto memory = processor.getParameters().state.getChildWithName(memoryType);
    const int front = static_cast<int>(currentElement());
    processor.setJamFront(front);
    for (int e = 0; e < PluginProcessor::numElements; ++e)
    {
        if (e == front)
            continue;
        const auto kept = memory.getChildWithProperty(elementProperty, e);
        processor.setJamSound(e, kept.isValid() ? kept
                                                : jamLatched(initialSound(static_cast<choices::Element>(e))));
    }
}

juce::ValueTree PresetManager::jamLatched(juce::ValueTree sound) const
{
    // In Jam every element is latched, an element never visited yet too (it starts from its
    // initial sound). Its Latch can still be turned off in front of it, to play it live.
    if (!processor.isJamMode())
        return sound;
    if (auto value = sound.getChildWithProperty(idProperty, ids::playLatch); value.isValid())
        value.setProperty(valueProperty, 1.0f, nullptr);
    else
    {
        juce::ValueTree child(parameterType);
        child.setProperty(idProperty, ids::playLatch, nullptr);
        child.setProperty(valueProperty, 1.0f, nullptr);
        sound.appendChild(child, nullptr);
    }
    return sound;
}

namespace
{
juce::Identifier jamKeysProperty(int element)
{
    return juce::Identifier("jam.keys." + juce::String(element));
}
} // namespace

void PresetManager::rememberJamKeys()
{
    if (!processor.isJamPlaying())
        return; // paused already: what it paused stays remembered
    auto& state = processor.getParameters().state;
    for (int e = 0; e < PluginProcessor::numElements; ++e)
        state.setProperty(jamKeysProperty(e), processor.jamKeys(e), nullptr);
}

void PresetManager::pauseJam()
{
    rememberJamKeys();
    for (int e = 0; e < PluginProcessor::numElements; ++e)
        processor.setJamKeys(e, {});
}

void PresetManager::resumeJam()
{
    if (!canResumeJam())
        return;
    if (!processor.isJamMode())
        setJamMode(true);
    for (int e = 0; e < PluginProcessor::numElements; ++e)
        processor.setJamKeys(e, processor.getParameters().state.getProperty(jamKeysProperty(e)).toString());
}

bool PresetManager::canResumeJam() const
{
    const auto& state = processor.getParameters().state;
    for (int e = 0; e < PluginProcessor::numElements; ++e)
        if (state.getProperty(jamKeysProperty(e)).toString().isNotEmpty())
            return !processor.isHostPlaying(); // the jam rests while Cubase plays
    return false;
}

void PresetManager::setJamMode(bool on)
{
    auto& state = processor.getParameters().state;
    if (!on)
        pauseJam();
    state.setProperty("ui.jam.mode", on, nullptr);
    if (on)
    {
        // Every element latched: the one in front now, the others in what they keep.
        if (auto* latch = processor.getParameters().getParameter(ids::playLatch); latch->getValue() < 0.5f)
        {
            latch->beginChangeGesture();
            latch->setValueNotifyingHost(1.0f);
            latch->endChangeGesture();
        }
        processor.loadJamState(); // (Jam on, for jamLatched)
        for (auto kept : state.getChildWithName(memoryType))
            jamLatched(kept);
        refreshJam();
    }
    processor.loadJamState();
}

juce::String PresetManager::nextJamName() const
{
    for (int n = 1;; ++n)
        if (!library.fileFor("Jams", "Jam #" + juce::String(n)).existsAsFile())
            return "Jam #" + juce::String(n);
}

namespace
{
const juce::Identifier jamFileProperty{"ui.jamFile"}; // with the project, never inside a jam
} // namespace

juce::File PresetManager::currentJam() const
{
    const auto path = processor.getParameters().state.getProperty(jamFileProperty).toString();
    const auto file = juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
    return file.existsAsFile() ? file : juce::File();
}

bool PresetManager::saveJam(const juce::String& name)
{
    if (presets::PresetLibrary::cleanName(name).isEmpty())
        return false;
    // The whole project's sound: the element in front, the others kept, the patterns, the kick and
    // the jam's mix. Not the window (view, scroll) nor the preset link.
    auto state = processor.getParameters().copyState();
    for (int i = state.getNumProperties(); --i >= 0;)
        if (const auto key = state.getPropertyName(i).toString();
            (key.startsWith("ui.") && !key.startsWith("ui.jam.")) || key.startsWith("preset."))
            state.removeProperty(state.getPropertyName(i), nullptr);
    if (auto tempo = state.getChildWithProperty(idProperty, ids::internalTempo); tempo.isValid())
        state.removeChild(tempo, nullptr);
    processor.getPatternBank().writeTo(state);
    // rc.15 (Saar: the last arp state too): what each element plays from, so it comes back playing.
    // (Paused: what it was playing.)
    if (processor.isJamPlaying())
        for (int e = 0; e < PluginProcessor::numElements; ++e)
            state.setProperty(jamKeysProperty(e), processor.jamKeys(e), nullptr);
    const auto file = library.fileFor("Jams", name);
    if (!library.save(file, state::wrap(state)))
        return false;
    processor.getParameters().state.setProperty(jamFileProperty, file.getFullPathName(), nullptr);
    return true;
}

bool PresetManager::loadJam(const juce::File& file)
{
    const auto saved = presets::PresetLibrary::read(file);
    if (!saved)
        return false;
    const auto loaded = state::unwrap(*saved, PluginProcessor::parametersType);
    if (!loaded)
        return false;
    // Every parameter as a gesture (Cubase hears it); the others' kept sounds, the jam's mix and
    // the patterns replaced; the window stays as it is.
    auto& state = processor.getParameters().state;
    apply(*loaded, true);
    if (auto memory = state.getChildWithName(memoryType); memory.isValid())
        state.removeChild(memory, nullptr);
    if (auto kept = loaded->getChildWithName(memoryType); kept.isValid())
        state.appendChild(kept.createCopy(), nullptr);
    for (int i = 0; i < loaded->getNumProperties(); ++i)
        if (const auto key = loaded->getPropertyName(i); key.toString().startsWith("ui.jam."))
            state.setProperty(key, loaded->getProperty(key), nullptr);
    setCurrent({}, {}, false);
    state.setProperty(jamFileProperty, file.getFullPathName(), nullptr);
    refreshJam();
    // With Cubase playing the jam rests: its keys would only start when Cubase stops.
    if (loaded->hasProperty(jamKeysProperty(0)))
        for (int e = 0; e < PluginProcessor::numElements; ++e)
        {
            const auto keys = loaded->getProperty(jamKeysProperty(e)).toString();
            state.setProperty(jamKeysProperty(e), keys, nullptr);
            if (!processor.isHostPlaying())
                processor.setJamKeys(e, keys);
        }
    processor.loadJamState();
    return true;
}

void PresetManager::loadInit()
{
    apply(initialSound());
    setCurrent({}, {}, false);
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

bool PresetManager::save(bool withKick)
{
    const auto file = current();
    return file != juce::File() && saveAs(presets::PresetLibrary::nameOf(file), withKick);
}

bool PresetManager::saveAs(const juce::String& name, bool withKick)
{
    if (presets::PresetLibrary::cleanName(name).isEmpty())
        return false;
    // The sound with the patterns; not the window, the preset link, the other elements, the tempo.
    auto parameters = captureSound(withKick && kickElement());
    processor.getPatternBank().writeTo(parameters);

    const auto file = fileFor(name);
    if (!library.save(file, state::wrap(parameters)))
        return false;
    setCurrent(file, fingerprintOf(parameters), hasKick(parameters));
    return true;
}

bool PresetManager::removeCurrent()
{
    if (!presets::PresetLibrary::remove(current()))
        return false;
    setCurrent({}, {}, false);
    return true;
}

} // namespace elementary
