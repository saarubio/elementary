#include "core/ParameterLayout.h"

#include "core/Choices.h"
#include "core/FactorModel.h"
#include "core/Levels.h"
#include "core/ModRouting.h"
#include "core/ParameterIds.h"

namespace elementary
{
namespace
{

using Range = juce::NormalisableRange<float>;
using ToText = std::function<juce::String(float, int)>;

juce::String formatMilliseconds(float ms, int)
{
    // Note: juce::String(value, 0) prints every digit, so whole numbers are rounded explicitly.
    if (ms < 10.0f)
        return juce::String(ms, 1) + " ms";
    if (ms < 1000.0f)
        return juce::String(juce::roundToInt(ms)) + " ms";
    return juce::String(ms / 1000.0f, 2) + " s";
}

juce::String formatHertz(float hz, int)
{
    if (hz < 10.0f)
        return juce::String(hz, 2) + " Hz";
    if (hz < 1000.0f)
        return juce::String(juce::roundToInt(hz)) + " Hz";
    return juce::String(hz / 1000.0f, 2) + " kHz";
}

juce::String formatPercent(float value, int)
{
    return juce::String(juce::roundToInt(value * 100.0f)) + "%";
}

juce::String formatBipolarPercent(float value, int)
{
    const int percent = juce::roundToInt(value * 100.0f);
    return (percent > 0 ? "+" : "") + juce::String(percent) + "%";
}

juce::String formatDecibels(float db, int)
{
    return juce::String(db, 1) + " dB";
}

juce::String formatPlain(float value, int) // v1.7: the Kick Factors, 0..100
{
    return juce::String(juce::roundToInt(value));
}

juce::String formatCents(float cents, int)
{
    return juce::String(juce::roundToInt(cents)) + " ct";
}

Range skewedRange(float min, float max, float centre)
{
    Range range(min, max);
    range.setSkewForCentre(centre);
    return range;
}

Range envelopeAttackRange()
{
    return skewedRange(0.0f, 10000.0f, 200.0f); // 0 = instant (v0.6; was 0.5 ms)
}

Range envelopeDecayRange()
{
    return skewedRange(5.0f, 10000.0f, 400.0f);
}

Range envelopeReleaseRange()
{
    return skewedRange(5.0f, 20000.0f, 500.0f);
}

class LayoutBuilder
{
public:
    explicit LayoutBuilder(int versionHintToUse)
        : versionHint(versionHintToUse)
    {
    }

    void setVersion(int newVersionHint) { versionHint = newVersionHint; }

    void addFloat(const char* id, const juce::String& name, Range range, float defaultValue, ToText toText)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{id, versionHint}, name, range, defaultValue,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction(std::move(toText))));
    }

    void addInt(const char* id, const juce::String& name, int min, int max, int defaultValue)
    {
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id, versionHint}, name, min,
                                                             max, defaultValue));
    }

    void addInt(const char* id, const juce::String& name, int min, int max, int defaultValue,
                std::function<juce::String(int, int)> toText)
    {
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{id, versionHint}, name, min, max, defaultValue,
            juce::AudioParameterIntAttributes().withStringFromValueFunction(std::move(toText))));
    }

    void addBool(const juce::String& id, const juce::String& name, bool defaultValue)
    {
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{id, versionHint}, name,
                                                              defaultValue));
    }

    void addChoice(const char* id, const juce::String& name, const juce::StringArray& items, int defaultIndex)
    {
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{id, versionHint}, name,
                                                                items, defaultIndex));
    }

    juce::AudioProcessorValueTreeState::ParameterLayout take() { return std::move(layout); }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    int versionHint;
};

} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace choices;
    LayoutBuilder b(ids::introducedIn_0_1);

    // ---- v0.1: unchanged, in their original order ----
    b.addFloat(ids::masterGain, "Gain", Range(-48.0f, 6.0f, 0.1f), -6.0f, formatDecibels);
    b.addFloat(ids::shapeCutoff, "Cutoff",
               skewedRange(cutoffKnob::minHz, cutoffKnob::maxHz, cutoffKnob::centreHz), 2000.0f, formatHertz);
    b.addFloat(ids::shapeResonance, "Resonance", Range(0.0f, 1.0f), 0.2f, formatPercent);
    b.addFloat(ids::shapeAttack, "Attack", envelopeAttackRange(), 2.0f, formatMilliseconds);
    b.addFloat(ids::shapeDecay, "Decay", envelopeDecayRange(), 300.0f, formatMilliseconds);
    b.addFloat(ids::shapeSustain, "Sustain", Range(0.0f, 1.0f), 0.7f, formatPercent);
    b.addFloat(ids::shapeRelease, "Release", envelopeReleaseRange(), 200.0f, formatMilliseconds);

    // ---- v0.2: the full engine ----
    b.setVersion(ids::introducedIn_0_2);

    b.addFloat(ids::shapeEnvAmount, "Env Amount", Range(-1.0f, 1.0f), 0.3f, formatBipolarPercent);

    b.addChoice(ids::osc1Wave, "Osc 1 Wave", oscWaveNames, static_cast<int>(OscWave::saw));
    b.addInt(ids::osc1Octave, "Osc 1 Octave", -3, 3, 0);
    b.addInt(ids::osc1Semi, "Osc 1 Semi", -12, 12, 0);
    b.addFloat(ids::osc1Fine, "Osc 1 Fine", Range(-100.0f, 100.0f), 0.0f, formatCents);
    b.addFloat(ids::osc1Level, "Osc 1 Level", Range(0.0f, 1.0f), levels::knobFor(0.8f), formatPercent);
    b.addFloat(ids::osc1Detune, "Osc 1 Detune", Range(0.0f, 100.0f), 15.0f, formatCents);
    b.addFloat(ids::osc1Width, "Osc 1 Width", Range(0.0f, 1.0f), 0.6f, formatPercent);

    b.addChoice(ids::osc2Wave, "Osc 2 Wave", oscWaveNames, static_cast<int>(OscWave::square));
    b.addInt(ids::osc2Octave, "Osc 2 Octave", -3, 3, 0);
    b.addInt(ids::osc2Semi, "Osc 2 Semi", -12, 12, 0);
    b.addFloat(ids::osc2Fine, "Osc 2 Fine", Range(-100.0f, 100.0f), 0.0f, formatCents);
    b.addFloat(ids::osc2Level, "Osc 2 Level", Range(0.0f, 1.0f), 0.0f, formatPercent);

    b.addChoice(ids::subWave, "Sub Wave", subWaveNames, static_cast<int>(SubWave::sine));
    b.addChoice(ids::subOctave, "Sub Octave", subOctaveNames, 0);
    b.addFloat(ids::subLevel, "Sub Level", Range(0.0f, 1.0f), 0.0f, formatPercent);

    b.addChoice(ids::noiseType, "Noise Type", noiseTypeNames, static_cast<int>(NoiseType::white));
    b.addFloat(ids::noiseLevel, "Noise Level", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::noiseHighPass, "Noise High-pass", skewedRange(20.0f, 10000.0f, 500.0f), 20.0f,
               formatHertz);

    b.addChoice(ids::filterType, "Filter Type", filterTypeNames, static_cast<int>(FilterType::ladder24));
    b.addFloat(ids::filterDrive, "Filter Drive", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::filterKeyTrack, "Key Track", Range(0.0f, 1.0f), 0.5f, formatPercent);
    b.addFloat(ids::filterAccent, "Accent", Range(0.0f, 1.0f), 0.3f, formatPercent);
    b.addFloat(ids::filterEnvAttack, "Filter Attack", envelopeAttackRange(), 1.0f, formatMilliseconds);
    b.addFloat(ids::filterEnvDecay, "Filter Decay", envelopeDecayRange(), 300.0f, formatMilliseconds);
    b.addFloat(ids::filterEnvSustain, "Filter Sustain", Range(0.0f, 1.0f), 0.3f, formatPercent);
    b.addFloat(ids::filterEnvRelease, "Filter Release", envelopeReleaseRange(), 200.0f, formatMilliseconds);

    b.addFloat(ids::modEnvAttack, "Mod Attack", envelopeAttackRange(), 1.0f, formatMilliseconds);
    b.addFloat(ids::modEnvDecay, "Mod Decay", envelopeDecayRange(), 300.0f, formatMilliseconds);
    b.addFloat(ids::modEnvAmount, "Mod Amount", Range(-1.0f, 1.0f), 0.0f, formatBipolarPercent);
    b.addChoice(ids::modEnvTarget, "Mod Target", modEnvTargetNames, static_cast<int>(ModEnvTarget::pitch));

    b.addChoice(ids::voiceMode, "Voice Mode", voiceModeNames, static_cast<int>(VoiceMode::poly));
    b.addFloat(ids::voiceGlide, "Glide", skewedRange(0.0f, 2000.0f, 150.0f), 0.0f, formatMilliseconds);
    b.addInt(ids::voicePolyphony, "Voices", 1, 16, 8);
    b.addInt(ids::voiceBendRange, "Bend Range", 0, 24, 2);

    const LfoShape defaultShapes[ids::numLfos] = {LfoShape::sine, LfoShape::sawDown, LfoShape::triangle};
    const int defaultRates[ids::numLfos] = {4, 12, 2}; // 1 bar, 1/16, 4 bars
    const char* lfoNames[ids::numLfos] = {"LFO 1", "LFO 2", "LFO 3"};
    for (int i = 0; i < ids::numLfos; ++i)
    {
        const juce::String name(lfoNames[i]);
        b.addChoice(ids::lfoShape[i], name + " Shape", lfoShapeNames, static_cast<int>(defaultShapes[i]));
        b.addChoice(ids::lfoRate[i], name + " Rate", namesOf(choices::lfoRates), defaultRates[i]);
    }

    b.addChoice(ids::driveType, "Drive Type", driveTypeNames, static_cast<int>(DriveType::tube));
    b.addFloat(ids::driveAmount, "Drive", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::chorusRate, "Chorus Rate", skewedRange(0.05f, 5.0f, 0.8f), 0.6f, formatHertz);
    b.addFloat(ids::chorusDepth, "Chorus Depth", Range(0.0f, 1.0f), 0.4f, formatPercent);
    b.addFloat(ids::chorusMix, "Chorus Mix", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addChoice(ids::delayTime, "Delay Time", namesOf(delayTimes), 4); // 1/8.
    b.addFloat(ids::delayFeedback, "Delay Feedback", Range(0.0f, 0.95f), 0.35f, formatPercent);
    b.addFloat(ids::delayMix, "Delay Mix", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::reverbSize, "Reverb Size", Range(0.0f, 1.0f), 0.6f, [](float v, int)
               { return juce::String(choices::reverbSeconds(v), 1) + " s"; }); // shown as decay time (v0.6)
    b.addFloat(ids::reverbDamping, "Reverb Damping", Range(0.0f, 1.0f), 0.4f, formatPercent);
    b.addFloat(ids::reverbPreDelay, "Reverb Pre-delay", Range(0.0f, 200.0f), 20.0f, formatMilliseconds);
    b.addFloat(ids::reverbMix, "Reverb Mix", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::eqLow, "EQ Low", Range(-12.0f, 12.0f, 0.1f), 0.0f, formatDecibels);
    b.addFloat(ids::eqMid, "EQ Mid", Range(-12.0f, 12.0f, 0.1f), 0.0f, formatDecibels);
    b.addFloat(ids::eqHigh, "EQ High", Range(-12.0f, 12.0f, 0.1f), 0.0f, formatDecibels);
    b.addFloat(ids::mobileAmount, "Mobile", Range(0.0f, 1.0f), 0.0f, formatPercent);

    // ---- v0.3: Factors, genre, Link switches, Osc 2 completed ----
    b.setVersion(ids::introducedIn_0_3);

    b.addFloat(ids::osc2Detune, "Osc 2 Detune", Range(0.0f, 100.0f), 15.0f, formatCents);
    b.addFloat(ids::osc2Width, "Osc 2 Width", Range(0.0f, 1.0f), 0.6f, formatPercent);

    b.addChoice(ids::element, "Element", elementNames, static_cast<int>(Element::bassline));
    b.addChoice(ids::genre, "Genre", genreNames, static_cast<int>(Genre::goa));

    // Slots are named generically for the host; the editor shows each element's names.
    const float factorDefaults[ids::numFactors] = {65.0f, 55.0f, 30.0f, 35.0f, 40.0f};
    for (int i = 0; i < ids::numFactors; ++i)
        b.addFloat(ids::factor[i], "Factor " + juce::String(i + 1), Range(0.0f, 100.0f), factorDefaults[i],
                   [](float v, int) { return juce::String(juce::roundToInt(v)); });

    // The Link switches up to v1.1 (v1.2 appends Acid's three at the end of the list).
    const char* linkNames[] = {"Cutoff",    "Resonance", "Env Amount",   "Attack",         "Decay",
                               "Sustain",   "Release",   "Filter Decay", "Filter Sustain", "Filter Drive",
                               "Sub Level", "Glide",     "Voice Mode",   "Mobile"};
    for (int i = 0; i < static_cast<int>(factors::Linkable::accent); ++i)
        b.addBool(factors::linkIdFor(factors::linkableAt(i)), juce::String(linkNames[i]) + " Linked", true);

    // ---- v0.4: play strip and trance gate ----
    b.setVersion(ids::introducedIn_0_4);

    b.addChoice(ids::playPattern, "Pattern", playPatternNames, static_cast<int>(PlayPattern::off));
    b.addBool(ids::playLatch, "Latch", false);
    b.addFloat(ids::playLength, "Note Length", Range(0.05f, 1.0f), 0.6f, formatPercent);
    b.addFloat(ids::playSwing, "Swing", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::duckAmount, "Duck", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::internalTempo, "Internal Tempo", Range(60.0f, 200.0f, 1.0f), 145.0f,
               [](float v, int) { return juce::String(juce::roundToInt(v)) + " BPM"; });

    b.addBool(ids::gateOn, "Gate On", false);
    b.addChoice(ids::gateSteps, "Gate Steps", gateStepCountNames, 0);
    b.addChoice(ids::gateRate, "Gate Rate", namesOf(gateRates), 1); // 1/16
    b.addFloat(ids::gateDepth, "Gate Depth", Range(0.0f, 1.0f), 1.0f, formatPercent);
    b.addFloat(ids::gateSwing, "Gate Swing", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::gateMix, "Gate Mix", Range(0.0f, 1.0f), 1.0f, formatPercent);
    for (int i = 0; i < ids::numGateSteps; ++i) // default: full on every other 16th
        b.addChoice(ids::gateStep[i], "Gate Step " + juce::String(i + 1), gateLevelNames,
                    static_cast<int>(i % 2 == 0 ? GateLevel::full : GateLevel::off));

    // ---- v0.6: 64 gate steps, delay and reverb rebuilt ----
    b.setVersion(ids::introducedIn_0_6);

    b.addBool(ids::delayPingPong, "Delay Ping-Pong", true);
    b.addFloat(ids::spaceDuck, "Space Duck", Range(0.0f, 1.0f), 0.3f, formatPercent);

    // ---- v0.7: ARP octave range ("ARP Plain" was appended to the Pattern menu) ----
    b.setVersion(ids::introducedIn_0_7);
    b.addChoice(ids::arpOctaves, "ARP Octaves", arpOctaveNames, 0);

    // ---- v0.9: phase ----
    b.setVersion(ids::introducedIn_0_9);
    const auto degrees = [](float v, int)
    { return juce::String(juce::roundToInt(v)) + juce::String(juce::CharPointer_UTF8("\xc2\xb0")); };
    b.addBool(ids::osc1PhaseReset, "Osc 1 Phase Reset", true);
    b.addFloat(ids::osc1Phase, "Osc 1 Phase", Range(0.0f, 360.0f, 1.0f), 0.0f, degrees);
    b.addBool(ids::osc2PhaseReset, "Osc 2 Phase Reset", true);
    b.addFloat(ids::osc2Phase, "Osc 2 Phase", Range(0.0f, 360.0f, 1.0f), 0.0f, degrees);
    for (int i = 0; i < ids::numLfos; ++i)
    {
        const juce::String name = "LFO " + juce::String(i + 1);
        b.addBool(ids::lfoRetrigger[i], name + " Retrigger", false);
        b.addFloat(ids::lfoPhase[i], name + " Phase", Range(0.0f, 360.0f, 1.0f), 0.0f, degrees);
    }
    b.addFloat(ids::lowMono, "Low Mono", Range(0.0f, 300.0f, 1.0f), 120.0f,
               [](float hz, int) { return hz < 1.0f ? juce::String("Off") : formatHertz(hz, 0); });
    b.addFloat(ids::duckOffset, "Duck Nudge", Range(-20.0f, 40.0f, 1.0f), 0.0f,
               [](float ms, int)
               {
                   const int whole = juce::roundToInt(ms);
                   return (whole > 0 ? "+" : "") + juce::String(whole) + " ms";
               });

    // ---- v0.10: random start phase ----
    b.setVersion(ids::introducedIn_0_10);
    b.addFloat(ids::osc1PhaseRandom, "Osc 1 Phase Random", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::osc2PhaseRandom, "Osc 2 Phase Random", Range(0.0f, 1.0f), 0.0f, formatPercent);

    // ---- v0.11: filter envelope curve, LFO polarity ----
    b.setVersion(ids::introducedIn_0_11);
    b.addFloat(ids::filterEnvCurve, "Filter Curve", Range(0.0f, 1.0f), 0.4f, formatPercent);
    // A new LFO swings one way from the knob (Saar: depth always starts from the knob).
    for (int i = 0; i < ids::numLfos; ++i)
        b.addBool(ids::lfoUnipolar[i], "LFO " + juce::String(i + 1) + " Unipolar", true);

    // ---- v1.1: modulation everywhere ----
    b.setVersion(ids::introducedIn_1_1);
    const auto typeName = [](int value, int)
    {
        switch (static_cast<modulation::Type>(value))
        {
        case modulation::Type::lfo:
            return juce::String("LFO");
        case modulation::Type::envelope:
            return juce::String("Envelope");
        case modulation::Type::velocity:
            return juce::String("Velocity");
        case modulation::Type::off:
            break;
        }
        return juce::String("Off");
    };
    for (int i = 0; i < ids::numModSlots; ++i)
    {
        const auto type = i < 2 ? modulation::Type::lfo : modulation::Type::off; // two LFOs to start
        b.addInt(ids::modType[i], "Mod " + juce::String(i + 1) + " Type", 0, modulation::maxType,
                 static_cast<int>(type), typeName);
    }
    b.addChoice(ids::lfo4Shape, "LFO 4 Shape", lfoShapeNames, static_cast<int>(LfoShape::sine));
    b.addChoice(ids::lfo4Rate, "LFO 4 Rate", namesOf(choices::lfoRates), 4); // 1 bar
    b.addBool(ids::lfo4Retrigger, "LFO 4 Retrigger", false);
    b.addFloat(ids::lfo4Phase, "LFO 4 Phase", Range(0.0f, 360.0f, 1.0f), 0.0f, degrees);
    b.addBool(ids::lfo4Unipolar, "LFO 4 Unipolar", true);
    for (int i = 0; i < ids::numModSlots; ++i)
    {
        const juce::String name = "Mod " + juce::String(i + 1) + " Env ";
        b.addFloat(ids::modEnvelopeAttack[i], name + "Attack", envelopeAttackRange(), 5.0f,
                   formatMilliseconds);
        b.addFloat(ids::modEnvelopeDecay[i], name + "Decay", envelopeDecayRange(), 300.0f,
                   formatMilliseconds);
        b.addFloat(ids::modEnvelopeSustain[i], name + "Sustain", Range(0.0f, 1.0f), 0.0f, formatPercent);
        b.addFloat(ids::modEnvelopeRelease[i], name + "Release", envelopeReleaseRange(), 200.0f,
                   formatMilliseconds);
    }
    const auto sourceName = [](int value, int)
    { return value == 0 ? juce::String("None") : "Mod " + juce::String(value); };
    const auto targetName = [](int value, int)
    { return juce::String(modulation::destinationAt(value).name); };
    for (int i = 0; i < ids::numRoutes; ++i)
    {
        const juce::String name = "Route " + juce::String(i + 1);
        b.addInt(ids::routeSource[i], name + " Source", 0, modulation::maxSource, 0, sourceName);
        b.addInt(ids::routeTarget[i], name + " Target", 0, modulation::maxDestination, 0, targetName);
        b.addFloat(ids::routeDepth[i], name + " Depth", Range(-1.0f, 1.0f), 0.0f, formatBipolarPercent);
    }
    for (int i = 0; i < ids::numRoutes; ++i)
        b.addFloat(ids::routeSmooth[i], "Route " + juce::String(i + 1) + " Smooth",
                   skewedRange(0.0f, 2000.0f, 150.0f), 0.0f,
                   [](float ms, int) { return ms < 0.5f ? juce::String("Off") : formatMilliseconds(ms, 0); });

    // ---- v1.2: Acid's Link switches ----
    b.setVersion(ids::introducedIn_1_2);
    b.addBool(factors::linkIdFor(factors::Linkable::accent), "Accent Linked", true);
    b.addBool(factors::linkIdFor(factors::Linkable::driveAmount), "Drive Linked", true);
    b.addBool(factors::linkIdFor(factors::Linkable::delayMix), "Delay Mix Linked", true);
    b.addFloat(ids::driveBoost, "Drive Boost", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addBool(factors::linkIdFor(factors::Linkable::driveBoost), "Drive Boost Linked", true);
    b.addChoice(ids::eqMode, "EQ Mode", eqModeNames, static_cast<int>(EqMode::isolator));
    b.addChoice(ids::distType, "Distortion Type", distTypeNames, static_cast<int>(DistType::hardClip));
    b.addFloat(ids::distDrive, "Distortion Drive", Range(0.0f, 1.0f), 0.4f,
               [](float v, int) { return "+" + juce::String(juce::roundToInt(40.0f * v)) + " dB"; });
    b.addFloat(ids::distTone, "Distortion Tone", Range(0.0f, 1.0f), 0.5f, formatPercent);
    b.addFloat(ids::distMix, "Distortion Mix", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addBool(factors::linkIdFor(factors::Linkable::distDrive), "Distortion Drive Linked", true);
    b.addBool(factors::linkIdFor(factors::Linkable::distMix), "Distortion Mix Linked", true);

    // ---- v1.3: Smooth unison ----
    b.setVersion(ids::introducedIn_1_3);
    b.addInt(ids::osc1Voices, "Osc 1 Voices", 1, 10, 1);
    b.addInt(ids::osc2Voices, "Osc 2 Voices", 1, 10, 1);

    // ---- v1.4: Lead (vibrato, and the Link switches of the knobs Lead's Factors drive) ----
    b.setVersion(ids::introducedIn_1_4);
    b.addFloat(ids::vibratoDepth, "Vibrato Depth", Range(0.0f, 50.0f, 0.1f), 0.0f, formatCents);
    b.addFloat(ids::vibratoRate, "Vibrato Rate", Range(2.0f, 9.0f, 0.01f), 5.5f,
               [](float hz, int) { return juce::String(hz, 1) + " Hz"; });
    b.addFloat(ids::vibratoDelay, "Vibrato Delay", Range(0.0f, 1000.0f, 1.0f), 300.0f, formatMilliseconds);
    for (const auto linkable :
         {factors::Linkable::osc1Voices, factors::Linkable::osc1Detune, factors::Linkable::osc1Width,
          factors::Linkable::osc2Level, factors::Linkable::delayFeedback, factors::Linkable::reverbMix,
          factors::Linkable::reverbSize, factors::Linkable::vibratoDepth, factors::Linkable::vibratoDelay})
        b.addBool(factors::linkIdFor(linkable), juce::String(factors::parameterIdFor(linkable)) + " Linked",
                  true);

    // ---- v1.4.1: modulator bypass ----
    b.setVersion(ids::introducedIn_1_4_1);
    for (int i = 0; i < modulation::numModulators; ++i)
        b.addBool(ids::modBypass[i], "Mod " + juce::String(i + 1) + " Bypass", false);

    // ---- v1.5: Pad (the divine-pad units, and the Link switches of the knobs Pad's Factors drive) ----
    b.setVersion(ids::introducedIn_1_5);
    b.addChoice(ids::chorusMode, "Chorus Mode", chorusModeNames, static_cast<int>(ChorusMode::chorus));
    b.addFloat(ids::vowelPosition, "Vowel", Range(0.0f, 1.0f), 0.5f,
               [](float v, int) { return choices::vowelName(v); });
    b.addFloat(ids::vowelMix, "Vowel Mix", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::reverbShimmer, "Reverb Shimmer", Range(0.0f, 1.0f), 0.0f, formatPercent);
    b.addFloat(ids::lowCut, "Low Cut", Range(0.0f, 400.0f, 1.0f), 0.0f,
               [](float hz, int) { return hz < 1.0f ? juce::String("Off") : formatHertz(hz, 0); });
    for (const auto linkable :
         {factors::Linkable::noiseLevel, factors::Linkable::chorusMix, factors::Linkable::vowelPosition,
          factors::Linkable::vowelMix, factors::Linkable::reverbShimmer})
        b.addBool(factors::linkIdFor(linkable), juce::String(factors::parameterIdFor(linkable)) + " Linked",
                  true);
    b.addChoice(ids::padSweepLength, "Pad Movement Cycle", sweepLengthNames, 2); // rc.2: 4 bars
    b.addFloat(ids::gateEnvAttack, "Gate Env Attack", skewedRange(1.0f, 2000.0f, 60.0f), 3.0f,
               formatMilliseconds);
    b.addFloat(ids::gateEnvDecay, "Gate Env Decay", skewedRange(1.0f, 5000.0f, 300.0f), 200.0f,
               formatMilliseconds);
    b.addFloat(ids::gateEnvSustain, "Gate Env Sustain", Range(0.0f, 1.0f), 1.0f, formatPercent);
    b.addFloat(ids::gateEnvRelease, "Gate Env Release", skewedRange(1.0f, 5000.0f, 150.0f), 40.0f,
               formatMilliseconds);
    for (int i = 0; i < ids::numGateSteps; ++i)
        b.addBool(ids::gateTie[i], "Gate Tie " + juce::String(i + 1), false);

    // ---- v1.6: per-note envelopes, the sub's way around the filter ----
    b.setVersion(ids::introducedIn_1_6);
    for (int i = 0; i < modulation::numModulators; ++i)
        b.addBool(ids::modPerNote[i], "Mod " + juce::String(i + 1) + " Per Note", true);
    b.addBool(ids::subFilter, "Sub Through Filter", true);

    // ---- v1.7: the Kick ----
    b.setVersion(ids::introducedIn_1_7);
    b.addChoice(ids::kickSource, "Kick Source", kickSourceNames, 0); // v1.8
    b.addChoice(ids::kickTune, "Kick Tune", kickNoteNames, 1);       // F1
    // rc.5 (Saar: "all the way down I can still hear the kick"): down to Off; -12 dB at the centre.
    auto kickLevelRange = skewedRange(-60.0f, 6.0f, -12.0f);
    kickLevelRange.interval = 0.1f;
    b.addFloat(ids::kickLevel, "Kick Level", kickLevelRange, 0.0f, [](float db, int)
               { return db <= -59.5f ? juce::String("Off") : juce::String(db, 1) + " dB"; });
    // rc.3: the defaults are Saar's k1, fitted.
    const auto semitones = [](float v, int) { return juce::String(v, 1) + " st"; };
    b.addFloat(ids::kickSnap, "Kick Snap", Range(0.0f, 72.0f, 0.1f), 23.5f, semitones);
    b.addFloat(ids::kickSnapTime, "Kick Snap Time", skewedRange(0.2f, 15.0f, 3.0f), 5.1f, formatMilliseconds);
    b.addFloat(ids::kickSweep, "Kick Sweep", Range(0.0f, 72.0f, 0.1f), 48.9f, semitones);
    b.addFloat(ids::kickSweepTime, "Kick Sweep Time", skewedRange(10.0f, 300.0f, 90.0f), 101.0f,
               formatMilliseconds);
    b.addFloat(ids::kickCurve, "Kick Curve", Range(0.0f, 100.0f, 1.0f), 0.0f, formatPlain);
    b.addFloat(ids::kickHold, "Kick Hold", skewedRange(0.0f, 400.0f, 100.0f), 123.0f, formatMilliseconds);
    b.addFloat(ids::kickFade, "Kick Fade", skewedRange(2.0f, 400.0f, 90.0f), 100.0f, formatMilliseconds);
    b.addFloat(ids::kickFadeShape, "Kick Fade Shape", skewedRange(0.3f, 6.0f, 1.5f), 1.45f,
               [](float v, int) { return juce::String(v, 2); });
    b.addFloat(ids::kickClick, "Kick Click", Range(-60.0f, -6.0f, 0.1f), -36.6f, [](float db, int)
               { return db <= -59.5f ? juce::String("Off") : juce::String(db, 1) + " dB"; });
    b.addFloat(ids::kickClickTone, "Kick Click Tone", skewedRange(500.0f, 9000.0f, 2500.0f), 3000.0f,
               formatHertz);
    b.addFloat(ids::kickClickLength, "Kick Click Length", skewedRange(0.1f, 10.0f, 2.0f), 3.1f,
               formatMilliseconds);
    b.addFloat(ids::kickSub, "Kick Sub", Range(-12.0f, 9.0f, 0.1f), 4.8f, formatDecibels);
    b.addFloat(ids::kickWarmth, "Kick Warmth", Range(0.0f, 100.0f, 1.0f), 5.0f, formatPlain);
    b.addFloat(ids::kickDrive, "Kick Drive", Range(0.0f, 100.0f, 1.0f), 0.0f, formatPlain);
    // rc.4: the bass's lows dip under the kick, on its shape (crossover about 160 Hz: the research).
    b.addFloat(ids::kickDuck, "Duck Depth", Range(0.0f, 100.0f, 1.0f), 80.0f, formatPlain);
    b.addFloat(ids::kickSplit, "Duck Split", skewedRange(60.0f, 400.0f, 160.0f), 160.0f, formatHertz);
    b.addFloat(ids::kickGap, "Duck Gap", Range(0.0f, 200.0f, 1.0f), 10.0f, formatMilliseconds);
    b.addFloat(ids::duckLength, "Duck Length", skewedRange(40.0f, 400.0f, 180.0f), 207.0f,
               formatMilliseconds);
    // rc.7, the tighter bass (Saar: a split-effects knob, Roll as a toggle, decay in 16ths).
    b.addFloat(ids::fxSplit, "FX Split", skewedRange(0.0f, 400.0f, 120.0f), 150.0f,
               [](float hz, int) { return hz < 1.0f ? juce::String("Off") : formatHertz(hz, 0); });
    b.addBool(ids::playRoll, "Roll", false);
    b.addBool(ids::envSync, "Decay in 16ths", true);

    b.setVersion(ids::introducedIn_1_9);
    for (int i = 0; i < ids::numModSlots; ++i)
        b.addBool(ids::lfoFlow[i], "LFO " + juce::String(i + 1) + " S&H Flow", false);

    return b.take();
}

} // namespace elementary
