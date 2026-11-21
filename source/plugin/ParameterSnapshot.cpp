#include "plugin/ParameterSnapshot.h"

#include "core/Choices.h"
#include "core/ParameterIds.h"

namespace elementary
{
namespace
{

template <typename Enum>
Enum asEnum(const std::atomic<float>* value) noexcept
{
    return static_cast<Enum>(juce::roundToInt(value->load()));
}

int asInt(const std::atomic<float>* value) noexcept
{
    return juce::roundToInt(value->load());
}

float asFloat(const std::atomic<float>* value) noexcept
{
    return value->load();
}

template <size_t N>
double beatsFor(const std::array<choices::TempoDivision, N>& divisions,
                const std::atomic<float>* value) noexcept
{
    return divisions[static_cast<size_t>(juce::jlimit(0, static_cast<int>(N) - 1, asInt(value)))].beats;
}

} // namespace

ParameterSnapshot::ParameterSnapshot(juce::AudioProcessorValueTreeState& parameters)
{
    auto get = [&parameters](const char* id)
    {
        auto* value = parameters.getRawParameterValue(id);
        jassert(value != nullptr); // every ID in ParameterIds.h must exist in the layout
        return value;
    };

    gain = get(ids::masterGain);
    cutoff = get(ids::shapeCutoff);
    resonance = get(ids::shapeResonance);
    envAmount = get(ids::shapeEnvAmount);
    attack = get(ids::shapeAttack);
    decay = get(ids::shapeDecay);
    sustain = get(ids::shapeSustain);
    release = get(ids::shapeRelease);

    osc1 = {get(ids::osc1Wave), get(ids::osc1Octave), get(ids::osc1Semi), get(ids::osc1Fine),
            get(ids::osc1Level)};
    osc2 = {get(ids::osc2Wave), get(ids::osc2Octave), get(ids::osc2Semi), get(ids::osc2Fine),
            get(ids::osc2Level)};
    unison = get(ids::osc1Unison);
    detune = get(ids::osc1Detune);
    width = get(ids::osc1Width);

    subWave = get(ids::subWave);
    subOctave = get(ids::subOctave);
    subLevel = get(ids::subLevel);
    noiseType = get(ids::noiseType);
    noiseLevel = get(ids::noiseLevel);
    noiseHighPass = get(ids::noiseHighPass);

    filterType = get(ids::filterType);
    filterDrive = get(ids::filterDrive);
    keyTrack = get(ids::filterKeyTrack);
    accent = get(ids::filterAccent);
    filterAttack = get(ids::filterEnvAttack);
    filterDecay = get(ids::filterEnvDecay);
    filterSustain = get(ids::filterEnvSustain);
    filterRelease = get(ids::filterEnvRelease);

    modAttack = get(ids::modEnvAttack);
    modDecay = get(ids::modEnvDecay);
    modAmount = get(ids::modEnvAmount);
    modTarget = get(ids::modEnvTarget);

    voiceMode = get(ids::voiceMode);
    glide = get(ids::voiceGlide);
    polyphony = get(ids::voicePolyphony);
    bendRange = get(ids::voiceBendRange);

    for (size_t i = 0; i < lfos.size(); ++i)
        lfos[i] = {get(ids::lfoShape[i]), get(ids::lfoRate[i]), get(ids::lfoDepth[i]),
                   get(ids::lfoTarget[i])};

    driveType = get(ids::driveType);
    driveAmount = get(ids::driveAmount);
    chorusRate = get(ids::chorusRate);
    chorusDepth = get(ids::chorusDepth);
    chorusMix = get(ids::chorusMix);
    delayTime = get(ids::delayTime);
    delayFeedback = get(ids::delayFeedback);
    delayMix = get(ids::delayMix);
    reverbSize = get(ids::reverbSize);
    reverbDamping = get(ids::reverbDamping);
    reverbPreDelay = get(ids::reverbPreDelay);
    reverbMix = get(ids::reverbMix);
    eqLow = get(ids::eqLow);
    eqMid = get(ids::eqMid);
    eqHigh = get(ids::eqHigh);
    mobile = get(ids::mobileAmount);
}

void ParameterSnapshot::read(dsp::EngineSettings& s) const noexcept
{
    using namespace choices;

    s.gainDb = asFloat(gain);
    s.cutoffHz = asFloat(cutoff);
    s.resonance = asFloat(resonance);
    s.envAmount = asFloat(envAmount);
    s.ampAttackMs = asFloat(attack);
    s.ampDecayMs = asFloat(decay);
    s.ampSustain = asFloat(sustain);
    s.ampReleaseMs = asFloat(release);

    auto readOscillator = [](const OscillatorValues& v, dsp::OscillatorSettings& o)
    {
        o.wave = asEnum<OscWave>(v.wave);
        o.octave = asInt(v.octave);
        o.semitones = asInt(v.semi);
        o.fineCents = asFloat(v.fine);
        o.level = asFloat(v.level);
    };
    readOscillator(osc1, s.osc1);
    readOscillator(osc2, s.osc2);
    s.unison = asInt(unison);
    s.detuneCents = asFloat(detune);
    s.width = asFloat(width);

    s.subWave = asEnum<SubWave>(subWave);
    s.subOctaveIndex = asInt(subOctave);
    s.subLevel = asFloat(subLevel);
    s.noiseType = asEnum<NoiseType>(noiseType);
    s.noiseLevel = asFloat(noiseLevel);
    s.noiseHighPassHz = asFloat(noiseHighPass);

    s.filterType = asEnum<FilterType>(filterType);
    s.filterDrive = asFloat(filterDrive);
    s.keyTrack = asFloat(keyTrack);
    s.accent = asFloat(accent);
    s.filterAttackMs = asFloat(filterAttack);
    s.filterDecayMs = asFloat(filterDecay);
    s.filterSustain = asFloat(filterSustain);
    s.filterReleaseMs = asFloat(filterRelease);

    s.modAttackMs = asFloat(modAttack);
    s.modDecayMs = asFloat(modDecay);
    s.modAmount = asFloat(modAmount);
    s.modTarget = asEnum<ModEnvTarget>(modTarget);

    s.voiceMode = asEnum<VoiceMode>(voiceMode);
    s.glideMs = asFloat(glide);
    s.polyphony = asInt(polyphony);
    s.bendRangeSemitones = asInt(bendRange);

    for (size_t i = 0; i < lfos.size(); ++i)
    {
        s.lfos[i].shape = asEnum<LfoShape>(lfos[i].shape);
        s.lfos[i].beats = beatsFor(lfoRates, lfos[i].rate);
        s.lfos[i].depth = asFloat(lfos[i].depth);
        s.lfos[i].target = asEnum<LfoTarget>(lfos[i].target);
    }

    s.driveType = asEnum<DriveType>(driveType);
    s.driveAmount = asFloat(driveAmount);
    s.chorusRateHz = asFloat(chorusRate);
    s.chorusDepth = asFloat(chorusDepth);
    s.chorusMix = asFloat(chorusMix);
    s.delayBeats = beatsFor(delayTimes, delayTime);
    s.delayFeedback = asFloat(delayFeedback);
    s.delayMix = asFloat(delayMix);
    s.reverbSize = asFloat(reverbSize);
    s.reverbDamping = asFloat(reverbDamping);
    s.reverbPreDelayMs = asFloat(reverbPreDelay);
    s.reverbMix = asFloat(reverbMix);
    s.eqLowDb = asFloat(eqLow);
    s.eqMidDb = asFloat(eqMid);
    s.eqHighDb = asFloat(eqHigh);
    s.mobileAmount = asFloat(mobile);
}

} // namespace elementary
