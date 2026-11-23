#include "core/FactorModel.h"

#include "core/ParameterIds.h"

#include <cmath>

namespace elementary::factors
{
namespace
{

// Bit masks for the Bassline Factors.
constexpr std::uint8_t punch = 1u << 0;
constexpr std::uint8_t sub = 1u << 1;
constexpr std::uint8_t slide = 1u << 2;
constexpr std::uint8_t production = 1u << 3;
constexpr std::uint8_t mobile = 1u << 4;

struct GenreVoicing
{
    float baseCutoffHz; // cutoff with Punch and Production at zero
    float decayScale;   // longer or shorter plucks
    float driveBase;    // saturation floor
};

GenreVoicing voicingFor(choices::Genre genre) noexcept
{
    switch (genre)
    {
    case choices::Genre::melodicTechno:
        return {90.0f, 1.35f, 0.05f}; // deeper, rounder, longer notes
    case choices::Genre::trance:
        return {150.0f, 0.85f, 0.08f}; // brighter, shorter offbeat plucks
    case choices::Genre::goa:
        break;
    }
    return {120.0f, 1.0f, 0.10f}; // Goa: tight rolling 16ths
}

} // namespace

const char* parameterIdFor(Linkable linkable) noexcept
{
    switch (linkable)
    {
    case Linkable::cutoff:
        return ids::shapeCutoff;
    case Linkable::resonance:
        return ids::shapeResonance;
    case Linkable::envAmount:
        return ids::shapeEnvAmount;
    case Linkable::attack:
        return ids::shapeAttack;
    case Linkable::decay:
        return ids::shapeDecay;
    case Linkable::sustain:
        return ids::shapeSustain;
    case Linkable::release:
        return ids::shapeRelease;
    case Linkable::filterEnvDecay:
        return ids::filterEnvDecay;
    case Linkable::filterEnvSustain:
        return ids::filterEnvSustain;
    case Linkable::filterDrive:
        return ids::filterDrive;
    case Linkable::subLevel:
        return ids::subLevel;
    case Linkable::glide:
        return ids::voiceGlide;
    case Linkable::voiceMode:
        return ids::voiceMode;
    case Linkable::mobile:
        return ids::mobileAmount;
    case Linkable::count:
        break;
    }
    jassertfalse;
    return "";
}

const juce::String& linkIdFor(Linkable linkable)
{
    static const auto table = []
    {
        std::array<juce::String, numLinkables> ids;
        for (int i = 0; i < numLinkables; ++i)
            ids[static_cast<size_t>(i)] = juce::String(parameterIdFor(linkableAt(i))) + ".linked";
        return ids;
    }();
    return table[static_cast<size_t>(linkable)];
}

const std::array<FactorInfo, numFactors>& infoFor(choices::Element) noexcept
{
    // Acid, Lead and Pad get their own Factors in v1.1 to v1.3.
    static const std::array<FactorInfo, numFactors> bassline{{{"Punch", "pluck and click"},
                                                              {"Sub", "low-end weight"},
                                                              {"Slide", "legato glide"},
                                                              {"Production", "classic to modern"},
                                                              {"Mobile", "phone translation"}}};
    return bassline;
}

std::uint8_t driversOf(choices::Element, Linkable linkable) noexcept
{
    switch (linkable)
    {
    case Linkable::cutoff:
        return punch | production;
    case Linkable::resonance:
    case Linkable::filterDrive:
        return production;
    case Linkable::envAmount:
    case Linkable::attack:
    case Linkable::decay:
    case Linkable::sustain:
    case Linkable::filterEnvDecay:
    case Linkable::filterEnvSustain:
        return punch;
    case Linkable::release:
    case Linkable::glide:
    case Linkable::voiceMode:
        return slide;
    case Linkable::subLevel:
        return sub | mobile;
    case Linkable::mobile:
        return mobile;
    case Linkable::count:
        break;
    }
    return 0;
}

Derived evaluate(const Inputs& in) noexcept
{
    const float p = juce::jlimit(0.0f, 1.0f, in.factors[0]);  // Punch
    const float s = juce::jlimit(0.0f, 1.0f, in.factors[1]);  // Sub
    const float sl = juce::jlimit(0.0f, 1.0f, in.factors[2]); // Slide
    const float pr = juce::jlimit(0.0f, 1.0f, in.factors[3]); // Production
    const float m = juce::jlimit(0.0f, 1.0f, in.factors[4]);  // Mobile
    const auto voicing = voicingFor(in.genre);
    const auto sixteenthMs = static_cast<float>(15000.0 / juce::jmax(40.0, in.bpm));

    Derived d;
    auto set = [&d](Linkable l, float v) { d.values[static_cast<size_t>(l)] = v; };

    // Punch: a brighter, faster pluck with a harder attack and less body.
    // Production: classic = darker, softer, saturated; modern = more defined.
    set(Linkable::cutoff,
        juce::jlimit(20.0f, 20000.0f, voicing.baseCutoffHz * std::exp2(2.2f * p + 1.0f * pr)));
    set(Linkable::resonance, 0.10f + 0.35f * pr);
    set(Linkable::envAmount, 0.25f + 0.60f * p);
    // Envelope times are real times (v0.6): Punch 65 = a 1.5 ms attack and a ~110 ms pluck.
    set(Linkable::attack, 12.0f * (1.0f - p) * (1.0f - p));
    set(Linkable::decay, 260.0f * std::exp2(-2.0f * p) * voicing.decayScale);
    set(Linkable::sustain, 0.80f - 0.70f * p);
    set(Linkable::filterEnvDecay, 420.0f * std::exp2(-2.5f * p) * voicing.decayScale);
    set(Linkable::filterEnvSustain, 0.15f * (1.0f - p));
    set(Linkable::filterDrive, voicing.driveBase + 0.35f * (1.0f - pr));

    // Sub: weight, trimmed back as Mobile adds audible harmonics (saves headroom).
    set(Linkable::subLevel, 0.9f * s * (1.0f - 0.3f * m));

    // Slide: glide as a fraction of a 16th so it scales with tempo; legato above zero.
    set(Linkable::glide, sl * 0.6f * sixteenthMs);
    set(Linkable::voiceMode,
        static_cast<float>(sl > 0.05f ? choices::VoiceMode::legato : choices::VoiceMode::mono));
    set(Linkable::release, 40.0f + 150.0f * sl);

    set(Linkable::mobile, m);

    // Compensation: more Punch and Sub sound louder, so pull the level back.
    d.trimDb = -3.0f * (p - 0.5f) - 2.0f * (s - 0.5f);
    d.driftCents = 6.0f * (1.0f - pr);
    d.resetPhase = pr > 0.5f;
    return d;
}

juce::String describe(const Inputs& in)
{
    const float p = in.factors[0];
    const float pr = in.factors[3];
    const juce::String punchWord = p > 0.6f ? "Tight, clicky" : p < 0.35f ? "Round, soft" : "Punchy";
    juce::String genreWords;
    switch (in.genre)
    {
    case choices::Genre::goa:
        genreWords = "rolling Goa bass";
        break;
    case choices::Genre::melodicTechno:
        genreWords = "sidechained techno bass";
        break;
    case choices::Genre::trance:
        genreWords = "offbeat trance bass";
        break;
    }
    const juce::String era = pr < 0.4f ? ", classic leaning" : pr > 0.6f ? ", modern and tight" : "";
    return punchWord + " " + genreWords + era;
}

} // namespace elementary::factors
