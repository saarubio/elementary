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
    : ParameterSnapshot(
          Lookup([&parameters](const juce::String& id)
                 { return static_cast<const std::atomic<float>*>(parameters.getRawParameterValue(id)); }))
{
}

ParameterSnapshot::ParameterSnapshot(const Lookup& lookup)
{
    auto get = [&lookup](const juce::String& id)
    {
        auto* value = lookup(id);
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

    osc1 = {get(ids::osc1Wave),  get(ids::osc1Octave),      get(ids::osc1Semi),  get(ids::osc1Fine),
            get(ids::osc1Level), get(ids::osc1Detune),      get(ids::osc1Width), get(ids::osc1PhaseReset),
            get(ids::osc1Phase), get(ids::osc1PhaseRandom), get(ids::osc1Voices)};
    osc2 = {get(ids::osc2Wave),  get(ids::osc2Octave),      get(ids::osc2Semi),  get(ids::osc2Fine),
            get(ids::osc2Level), get(ids::osc2Detune),      get(ids::osc2Width), get(ids::osc2PhaseReset),
            get(ids::osc2Phase), get(ids::osc2PhaseRandom), get(ids::osc2Voices)};

    subWave = get(ids::subWave);
    subOctave = get(ids::subOctave);
    subLevel = get(ids::subLevel);
    subFilter = get(ids::subFilter);
    kickSource = get(ids::kickSource);
    duckLength = get(ids::duckLength);
    kickTune = get(ids::kickTune);
    kickLevel = get(ids::kickLevel);
    kickSnap = get(ids::kickSnap);
    kickSnapTime = get(ids::kickSnapTime);
    kickSweep = get(ids::kickSweep);
    kickSweepTime = get(ids::kickSweepTime);
    kickCurve = get(ids::kickCurve);
    kickHold = get(ids::kickHold);
    kickFade = get(ids::kickFade);
    kickFadeShape = get(ids::kickFadeShape);
    kickClick = get(ids::kickClick);
    kickClickTone = get(ids::kickClickTone);
    kickClickLength = get(ids::kickClickLength);
    kickSub = get(ids::kickSub);
    kickWarmth = get(ids::kickWarmth);
    kickDrive = get(ids::kickDrive);
    kickDuck = get(ids::kickDuck);
    kickSplit = get(ids::kickSplit);
    kickGap = get(ids::kickGap);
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
    vibratoDepth = get(ids::vibratoDepth);
    vibratoRate = get(ids::vibratoRate);
    vibratoDelay = get(ids::vibratoDelay);
    polyphony = get(ids::voicePolyphony);
    bendRange = get(ids::voiceBendRange);

    for (int i = 0; i < modulation::numModulators; ++i)
        modulators[static_cast<size_t>(i)] = {get(ids::modType[i]),
                                              get(ids::slotLfoShape(i)),
                                              get(ids::slotLfoRate(i)),
                                              get(ids::slotLfoRetrigger(i)),
                                              get(ids::slotLfoPhase(i)),
                                              get(ids::slotLfoUnipolar(i)),
                                              get(ids::modEnvelopeAttack[i]),
                                              get(ids::modEnvelopeDecay[i]),
                                              get(ids::modEnvelopeSustain[i]),
                                              get(ids::modEnvelopeRelease[i]),
                                              get(ids::modBypass[i]),
                                              get(ids::modPerNote[i]),
                                              get(ids::lfoFlow[i])};
    for (int i = 0; i < modulation::numRoutes; ++i)
        routes[static_cast<size_t>(i)] = {get(ids::routeSource[i]), get(ids::routeTarget[i]),
                                          get(ids::routeDepth[i]), get(ids::routeSmooth[i])};

    driveType = get(ids::driveType);
    driveAmount = get(ids::driveAmount);
    driveBoost = get(ids::driveBoost);
    distType = get(ids::distType);
    distDrive = get(ids::distDrive);
    distTone = get(ids::distTone);
    distMix = get(ids::distMix);
    chorusRate = get(ids::chorusRate);
    chorusDepth = get(ids::chorusDepth);
    chorusMix = get(ids::chorusMix);
    chorusMode = get(ids::chorusMode);
    vowelPosition = get(ids::vowelPosition);
    vowelMix = get(ids::vowelMix);
    reverbShimmer = get(ids::reverbShimmer);
    lowCut = get(ids::lowCut);
    padSweepLength = get(ids::padSweepLength);
    gateEnvAttack = get(ids::gateEnvAttack);
    gateEnvDecay = get(ids::gateEnvDecay);
    gateEnvSustain = get(ids::gateEnvSustain);
    gateEnvRelease = get(ids::gateEnvRelease);
    for (size_t i = 0; i < gateTies.size(); ++i)
        gateTies[i] = get(ids::gateTie[i]);
    delayTime = get(ids::delayTime);
    delayFeedback = get(ids::delayFeedback);
    delayMix = get(ids::delayMix);
    reverbSize = get(ids::reverbSize);
    reverbDamping = get(ids::reverbDamping);
    reverbPreDelay = get(ids::reverbPreDelay);
    reverbMix = get(ids::reverbMix);
    eqLow = get(ids::eqLow);
    eqMode = get(ids::eqMode);
    eqMid = get(ids::eqMid);
    eqHigh = get(ids::eqHigh);
    mobile = get(ids::mobileAmount);

    element = get(ids::element);
    genre = get(ids::genre);
    for (size_t i = 0; i < factorValues.size(); ++i)
        factorValues[i] = get(ids::factor[i]);
    for (int i = 0; i < factors::numLinkables; ++i)
        linkValues[static_cast<size_t>(i)] = get(factors::linkIdFor(factors::linkableAt(i)).toRawUTF8());

    playPattern = get(ids::playPattern);
    playLatch = get(ids::playLatch);
    playLength = get(ids::playLength);
    playSwing = get(ids::playSwing);
    duck = get(ids::duckAmount);
    gateOn = get(ids::gateOn);
    gateSteps = get(ids::gateSteps);
    gateRate = get(ids::gateRate);
    gateDepth = get(ids::gateDepth);
    gateSwing = get(ids::gateSwing);
    gateMix = get(ids::gateMix);
    for (size_t i = 0; i < gateLevels.size(); ++i)
        gateLevels[i] = get(ids::gateStep[i]);
    delayPingPong = get(ids::delayPingPong);
    spaceDuck = get(ids::spaceDuck);
    arpOctaves = get(ids::arpOctaves);
    lowMono = get(ids::lowMono);
    fxSplit = get(ids::fxSplit);
    playRoll = get(ids::playRoll);
    envSync = get(ids::envSync);
    duckOffset = get(ids::duckOffset);
    filterCurve = get(ids::filterEnvCurve);
}

factors::Inputs ParameterSnapshot::factorInputs(double bpm, double ppq) const noexcept
{
    factors::Inputs inputs;
    inputs.element = asEnum<choices::Element>(element);
    inputs.genre = asEnum<choices::Genre>(genre);
    for (size_t i = 0; i < factorValues.size(); ++i)
        inputs.factors[i] = asFloat(factorValues[i]) / 100.0f;
    inputs.bpm = bpm;
    inputs.ppq = ppq;
    return inputs;
}

bool ParameterSnapshot::isLinked(factors::Linkable linkable) const noexcept
{
    return linkValues[static_cast<size_t>(linkable)]->load() >= 0.5f;
}

bool ParameterSnapshot::isFactorDriven(factors::Linkable linkable) const noexcept
{
    return isLinked(linkable) && factors::driversOf(asEnum<choices::Element>(element), linkable) != 0;
}

void ParameterSnapshot::read(dsp::EngineSettings& s, double bpm, double ppq) const noexcept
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
        o.voices = asInt(v.voices);
        o.detuneCents = asFloat(v.detune);
        o.width = asFloat(v.width);
        o.resetPhase = asFloat(v.phaseReset) >= 0.5f;
        o.phase = asFloat(v.phase) / 360.0f;
        o.phaseRandom = asFloat(v.phaseRandom);
    };
    readOscillator(osc1, s.osc1);
    readOscillator(osc2, s.osc2);

    s.subWave = asEnum<SubWave>(subWave);
    s.subOctaveIndex = asInt(subOctave);
    s.subLevel = asFloat(subLevel);
    s.subThroughFilter = asFloat(subFilter) >= 0.5f;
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
    s.filterCurve = asFloat(filterCurve);

    s.modAttackMs = asFloat(modAttack);
    s.modDecayMs = asFloat(modDecay);
    s.modAmount = asFloat(modAmount);
    s.modTarget = asEnum<ModEnvTarget>(modTarget);

    s.voiceMode = asEnum<VoiceMode>(voiceMode);
    s.glideMs = asFloat(glide);
    s.vibratoDepthCents = asFloat(vibratoDepth);
    s.vibratoRateHz = asFloat(vibratoRate);
    s.vibratoDelayMs = asFloat(vibratoDelay);
    s.polyphony = asInt(polyphony);
    s.bendRangeSemitones = asInt(bendRange);

    for (size_t i = 0; i < modulators.size(); ++i)
    {
        const auto& v = modulators[i];
        auto& m = s.modulators[i];
        m.type = asEnum<modulation::Type>(v.type);
        m.lfo.shape = asEnum<LfoShape>(v.shape);
        m.lfo.beats = beatsFor(lfoRates, v.rate);
        m.lfo.flow = asFloat(v.flow) >= 0.5f;
        m.lfo.retrigger = asFloat(v.retrigger) >= 0.5f;
        m.lfo.phase = asFloat(v.phase) / 360.0f;
        m.lfo.unipolar = asFloat(v.unipolar) >= 0.5f;
        m.attackMs = asFloat(v.attack);
        m.decayMs = asFloat(v.decay);
        m.sustain = asFloat(v.sustain);
        m.releaseMs = asFloat(v.release);
        m.bypass = asFloat(v.bypass) >= 0.5f;
        m.perNote = asFloat(v.perNote) >= 0.5f;
    }
    for (size_t i = 0; i < routes.size(); ++i)
    {
        auto& r = s.routes[i];
        r.source = asInt(routes[i].source);
        r.destination = asInt(routes[i].target);
        r.depth = asFloat(routes[i].depth);
        r.smoothMs = asFloat(routes[i].smooth);
        // A route from a modulator that is switched off (or bypassed, v1.4.1) plays nothing.
        if (r.source >= 1 && r.source <= modulation::numModulators &&
            (s.modulators[static_cast<size_t>(r.source - 1)].type == modulation::Type::off ||
             s.modulators[static_cast<size_t>(r.source - 1)].bypass))
            r.depth = 0.0f;
    }

    s.driveType = asEnum<DriveType>(driveType);
    s.driveAmount = asFloat(driveAmount);
    s.driveBoost = asFloat(driveBoost);
    s.distType = asEnum<DistType>(distType);
    s.distDrive = asFloat(distDrive);
    s.distTone = asFloat(distTone);
    s.distMix = asFloat(distMix);
    s.chorusRateHz = asFloat(chorusRate);
    s.chorusDepth = asFloat(chorusDepth);
    s.chorusMix = asFloat(chorusMix);
    s.chorusMode = asEnum<ChorusMode>(chorusMode);
    s.vowelPosition = asFloat(vowelPosition);
    s.vowelMix = asFloat(vowelMix);
    s.reverbShimmer = asFloat(reverbShimmer);
    s.lowCutHz = asFloat(lowCut);
    s.delayBeats = beatsFor(delayTimes, delayTime);
    s.delayFeedback = asFloat(delayFeedback);
    s.delayMix = asFloat(delayMix);
    s.reverbSize = asFloat(reverbSize);
    s.reverbDamping = asFloat(reverbDamping);
    s.reverbPreDelayMs = asFloat(reverbPreDelay);
    s.reverbMix = asFloat(reverbMix);
    s.eqLowDb = asFloat(eqLow);
    s.eqMode = asEnum<EqMode>(eqMode);
    s.eqMidDb = asFloat(eqMid);
    s.eqHighDb = asFloat(eqHigh);
    s.mobileAmount = asFloat(mobile);
    s.delayPingPong = asFloat(delayPingPong) >= 0.5f;
    s.spaceDuck = asFloat(spaceDuck);
    s.lowMonoHz = asFloat(lowMono);
    s.fxSplitHz = asFloat(fxSplit) < 1.0f ? 0.0f : asFloat(fxSplit);
    s.roll = asFloat(playRoll) >= 0.5f && (s.element == Element::bassline || s.element == Element::acid);

    s.element = asEnum<Element>(element);
    s.genre = asEnum<Genre>(genre);
    // v1.7: the Kick plays with the basslines only.
    // v1.8: the Kick element plays the kick; Bassline and Acid dip their lows on every beat, shaped
    // like a kick Length ms long (held for 55% of it, then faded).
    s.kick =
        dsp::makeKick(s.element == Element::kick, asInt(kickTune), asFloat(kickLevel), asFloat(kickSnap),
                      asFloat(kickSnapTime), asFloat(kickSweep), asFloat(kickSweepTime), asFloat(kickCurve),
                      asFloat(kickHold), asFloat(kickFade), asFloat(kickFadeShape), asFloat(kickClick),
                      asFloat(kickClickTone), asFloat(kickClickLength), asFloat(kickSub), asFloat(kickWarmth),
                      asFloat(kickDrive), 0.0f, 160.0f, 0.0f, bpm);
    s.kickFromMidi = asInt(kickSource) == 1;
    s.kickBeat = asInt(kickSource) == 0;
    const bool bass = s.element == Element::bassline || s.element == Element::acid;
    const float length = asFloat(duckLength);
    s.dip = dsp::makeKick(bass && asFloat(kickDuck) > 0.5f, 0, 0.0f, 0.0f, 1.0f, 0.0f, 10.0f, 0.0f,
                          0.55f * length, 0.45f * length, 1.45f, -60.0f, 3000.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                          asFloat(kickDuck), asFloat(kickSplit), asFloat(kickGap), bpm);
    s.play.pattern = asEnum<PlayPattern>(playPattern);
    // rc.3: the Kick's pattern player always runs a SEQ (A if the strip has none or an ARP).
    if (s.element == Element::kick &&
        !(s.play.pattern == PlayPattern::seqA || s.play.pattern == PlayPattern::seqB ||
          s.play.pattern == PlayPattern::seqC))
        s.play.pattern = PlayPattern::seqA;
    s.play.latch = asFloat(playLatch) >= 0.5f;
    s.play.length = asFloat(playLength);
    s.play.swing = asFloat(playSwing);
    s.play.arpOctaves = 1 + juce::jlimit(0, 2, asInt(arpOctaves));
    s.duckAmount = asFloat(duck);
    s.duckOffsetMs = asFloat(duckOffset);
    s.gate.on = asFloat(gateOn) >= 0.5f;
    s.gate.steps = 16 << juce::jlimit(0, 2, asInt(gateSteps)); // 16, 32 or 64
    s.gate.rateBeats = beatsFor(gateRates, gateRate);
    s.gate.depth = asFloat(gateDepth);
    s.gate.swing = asFloat(gateSwing);
    s.gate.mix = asFloat(gateMix);
    for (size_t i = 0; i < gateLevels.size(); ++i)
        s.gate.levels[i] = static_cast<std::uint8_t>(juce::jlimit(0, 2, asInt(gateLevels[i])));
    s.gate.envAttackMs = asFloat(gateEnvAttack);
    s.gate.envDecayMs = asFloat(gateEnvDecay);
    s.gate.envSustain = asFloat(gateEnvSustain);
    s.gate.envReleaseMs = asFloat(gateEnvRelease);
    s.gate.ties = 0;
    for (size_t i = 0; i < gateTies.size(); ++i)
        if (asFloat(gateTies[i]) >= 0.5f)
            s.gate.ties |= std::uint64_t{1} << i;
    s.padSweepBars = sweepLengthBars[static_cast<size_t>(juce::jlimit(0, 3, asInt(padSweepLength)))];

    applyFactors(s, bpm, ppq);

    // rc.7, Decay in 16ths: the decays as set are right at 145 BPM and follow the tempo (a 16th
    // is 103.4 ms there): 0.8 of a 16th stays 0.8 of a 16th at 132 or 148.
    if (asFloat(envSync) >= 0.5f)
    {
        const auto scale = static_cast<float>(145.0 / juce::jlimit(40.0, 300.0, bpm));
        s.ampDecayMs *= scale;
        s.filterDecayMs *= scale;
    }
}

void ParameterSnapshot::applyFactors(dsp::EngineSettings& s, double bpm, double ppq) const noexcept
{
    using factors::Linkable;
    const auto derived = factors::evaluate(factorInputs(bpm, ppq));

    // The Link switch decides the owner: linked = Factors, unlinked = the user's value. A knob the
    // current element's Factors do not drive keeps the user's value either way (v1.2).
    auto take = [this, &derived](Linkable linkable, float& field)
    {
        if (isFactorDriven(linkable))
            field = derived[linkable];
    };
    take(Linkable::cutoff, s.cutoffHz);
    take(Linkable::resonance, s.resonance);
    take(Linkable::envAmount, s.envAmount);
    take(Linkable::attack, s.ampAttackMs);
    take(Linkable::decay, s.ampDecayMs);
    take(Linkable::sustain, s.ampSustain);
    take(Linkable::release, s.ampReleaseMs);
    take(Linkable::filterEnvDecay, s.filterDecayMs);
    take(Linkable::filterEnvSustain, s.filterSustain);
    take(Linkable::filterDrive, s.filterDrive);
    take(Linkable::subLevel, s.subLevel);
    take(Linkable::glide, s.glideMs);
    take(Linkable::mobile, s.mobileAmount);
    take(Linkable::accent, s.accent);
    take(Linkable::driveAmount, s.driveAmount);
    take(Linkable::delayMix, s.delayMix);
    take(Linkable::driveBoost, s.driveBoost);
    take(Linkable::distDrive, s.distDrive);
    take(Linkable::distMix, s.distMix);
    take(Linkable::osc1Detune, s.osc1.detuneCents);
    take(Linkable::osc1Width, s.osc1.width);
    take(Linkable::osc2Level, s.osc2.level);
    take(Linkable::delayFeedback, s.delayFeedback);
    take(Linkable::reverbMix, s.reverbMix);
    take(Linkable::reverbSize, s.reverbSize);
    take(Linkable::vibratoDepth, s.vibratoDepthCents);
    take(Linkable::vibratoDelay, s.vibratoDelayMs);
    take(Linkable::noiseLevel, s.noiseLevel);
    take(Linkable::chorusMix, s.chorusMix);
    take(Linkable::vowelPosition, s.vowelPosition);
    take(Linkable::vowelMix, s.vowelMix);
    take(Linkable::reverbShimmer, s.reverbShimmer);
    if (isFactorDriven(Linkable::osc1Voices))
        s.osc1.voices = juce::roundToInt(derived[Linkable::osc1Voices]);
    if (isFactorDriven(Linkable::voiceMode))
        s.voiceMode = static_cast<choices::VoiceMode>(juce::roundToInt(derived[Linkable::voiceMode]));

    // With every link off the Factors do nothing at all: fully manual. Only links the element's
    // Factors actually drive count.
    bool anyLinked = false;
    for (int i = 0; i < factors::numLinkables; ++i)
        anyLinked = anyLinked || isFactorDriven(factors::linkableAt(i));
    s.factorTrimDb = anyLinked ? derived.trimDb : 0.0f;
    s.driftCents = anyLinked ? derived.driftCents : 0.0f;
    s.accentSweep = anyLinked ? derived.accentSweep : 0.0f;
    s.play.slideUse = anyLinked ? derived.slideUse : 1.0f;
    s.evolveCutoff = isFactorDriven(Linkable::cutoff) ? derived.evolve : 0.0f;
    s.evolveDecay = isFactorDriven(Linkable::filterEnvDecay) ? derived.evolve : 0.0f;
    s.padVowelSweep = isFactorDriven(Linkable::vowelPosition) ? derived.sweep : 0.0f;
    s.padSweep = isFactorDriven(Linkable::cutoff) ? derived.sweep : 0.0f;
}

} // namespace elementary
