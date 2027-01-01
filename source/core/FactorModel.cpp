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
    case Linkable::accent:
        return ids::filterAccent;
    case Linkable::driveAmount:
        return ids::driveAmount;
    case Linkable::delayMix:
        return ids::delayMix;
    case Linkable::driveBoost:
        return ids::driveBoost;
    case Linkable::distDrive:
        return ids::distDrive;
    case Linkable::distMix:
        return ids::distMix;
    case Linkable::osc1Voices:
        return ids::osc1Voices;
    case Linkable::osc1Detune:
        return ids::osc1Detune;
    case Linkable::osc1Width:
        return ids::osc1Width;
    case Linkable::osc2Level:
        return ids::osc2Level;
    case Linkable::delayFeedback:
        return ids::delayFeedback;
    case Linkable::reverbMix:
        return ids::reverbMix;
    case Linkable::reverbSize:
        return ids::reverbSize;
    case Linkable::vibratoDepth:
        return ids::vibratoDepth;
    case Linkable::vibratoDelay:
        return ids::vibratoDelay;
    case Linkable::noiseLevel:
        return ids::noiseLevel;
    case Linkable::chorusMix:
        return ids::chorusMix;
    case Linkable::vowelPosition:
        return ids::vowelPosition;
    case Linkable::vowelMix:
        return ids::vowelMix;
    case Linkable::reverbShimmer:
        return ids::reverbShimmer;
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

const std::array<FactorInfo, numFactors>& infoFor(choices::Element element) noexcept
{
    static const std::array<FactorInfo, numFactors> bassline{{{"Punch", "pluck and click"},
                                                              {"Sub", "low-end weight"},
                                                              {"Slide", "legato glide"},
                                                              {"Production", "classic to modern"},
                                                              {"Mobile", "phone translation"}}};
    static const std::array<FactorInfo, numFactors> acid{{{"Squelch", "muted to screaming"},
                                                          {"Accent", "flat to jumping"},
                                                          {"Slide", "quick to slow slides"},
                                                          {"Dirt", "clean to overdriven"},
                                                          {"Evolve", "fixed to wandering"}}};
    static const std::array<FactorInfo, numFactors> lead{{{"Saws", "one saw to a wall"},
                                                          {"Bite", "soft to aggressive"},
                                                          {"Shape", "pluck to held"},
                                                          {"Expression", "static to singing"},
                                                          {"Space", "upfront to far away"}}};
    static const std::array<FactorInfo, numFactors> pad{{{"Tone", "strings to angelic"},
                                                         {"Width", "centred to wrapping"},
                                                         {"Movement", "still to breathing"},
                                                         {"Swell", "instant to bloom"},
                                                         {"Space", "close to vast"}}};
    switch (element)
    {
    case choices::Element::acid:
        return acid;
    case choices::Element::lead:
        return lead;
    case choices::Element::pad:
        return pad;
    case choices::Element::bassline:
    case choices::Element::kick: // v1.8: no Factors (its page is the Kick section)
        break;
    }
    return bassline;
}

namespace
{

// Acid's Factors (v1.2), as bit masks.
constexpr std::uint8_t squelch = 1u << 0;
constexpr std::uint8_t accentFactor = 1u << 1;
constexpr std::uint8_t acidSlide = 1u << 2;
constexpr std::uint8_t dirt = 1u << 3;
constexpr std::uint8_t evolve = 1u << 4;

std::uint8_t acidDriversOf(Linkable linkable) noexcept
{
    switch (linkable)
    {
    case Linkable::cutoff:
        return squelch | evolve;
    case Linkable::resonance:
    case Linkable::envAmount:
        return squelch;
    case Linkable::filterEnvDecay:
        return squelch | evolve;
    case Linkable::accent:
        return accentFactor;
    case Linkable::release:
    case Linkable::glide:
    case Linkable::voiceMode:
        return acidSlide;
    case Linkable::filterDrive:
    case Linkable::driveAmount:
    case Linkable::delayMix:
    case Linkable::distDrive:
    case Linkable::distMix:
        return dirt;
    case Linkable::driveBoost: // rc.4: the Distortion does the dirt; Boost is the knob's own
    // The amp envelope, sub, mobile and filter sustain are the Acid sound's own (its Init).
    case Linkable::attack:
    case Linkable::decay:
    case Linkable::sustain:
    case Linkable::filterEnvSustain:
    case Linkable::subLevel:
    case Linkable::mobile:
    case Linkable::osc1Voices:
    case Linkable::osc1Detune:
    case Linkable::osc1Width:
    case Linkable::osc2Level:
    case Linkable::delayFeedback:
    case Linkable::reverbMix:
    case Linkable::reverbSize:
    case Linkable::vibratoDepth:
    case Linkable::vibratoDelay:
    case Linkable::noiseLevel:
    case Linkable::chorusMix:
    case Linkable::vowelPosition:
    case Linkable::vowelMix:
    case Linkable::reverbShimmer:
    case Linkable::count:
        break;
    }
    return 0;
}

Derived evaluateAcid(const Inputs& in) noexcept
{
    const float q = juce::jlimit(0.0f, 1.0f, in.factors[0]);  // Squelch
    const float a = juce::jlimit(0.0f, 1.0f, in.factors[1]);  // Accent
    const float sl = juce::jlimit(0.0f, 1.0f, in.factors[2]); // Slide
    const float d = juce::jlimit(0.0f, 1.0f, in.factors[3]);  // Dirt
    const float e = juce::jlimit(0.0f, 1.0f, in.factors[4]);  // Evolve
    const auto voicing = voicingFor(in.genre);

    Derived out;
    auto set = [&out](Linkable l, float v) { out.values[static_cast<size_t>(l)] = v; };

    // Evolve: the engine moves cutoff and decay along the song (evolveOctaves), on the same grid
    // as knob modulation, so an export plays exactly what was heard. Here only its amount.
    out.evolve = e;

    // Squelch: resonance (classic near two-thirds) and envelope depth rise, the cutoff comes down
    // so the sweep does the talking. The genre's voicing brightens or darkens the whole line.
    const float baseCutoff = 6.0f * voicing.baseCutoffHz; // 720 Hz in Goa
    // rc.2 (Saar: more extreme): resonance runs to the edge of self-oscillation, the envelope to
    // full, the cutoff two octaves down, and the decay lengthens for the long "wow".
    set(Linkable::cutoff, juce::jlimit(20.0f, 20000.0f, baseCutoff * std::exp2(-2.0f * q)));
    set(Linkable::resonance, 0.20f + 0.77f * q);
    // rc.3: Env Amount 100% now reaches the top of the cutoff's travel, so the same sweep as rc.2
    // sits lower on the knob (rc.2 scaled plain notes by 0.7).
    set(Linkable::envAmount, 0.245f + 0.455f * q);
    set(Linkable::filterEnvDecay, juce::jlimit(30.0f, 3000.0f, (150.0f + 650.0f * q) * voicing.decayScale));

    // Accent: how hard accented steps hit the filter and the level; the sweep ramps chained accents.
    set(Linkable::accent, 0.05f + 0.95f * a);
    out.accentSweep = a;

    // Slide (rc.3, as on a 303): every slide the pattern marks always connects (legato, no new
    // envelope), and only slides glide; plain notes jump. Slide sets how long the glide takes,
    // in fixed time like the 303's: a 15 ms time constant at zero (there in about 45 ms) to
    // 50 ms at full (about 150 ms, a 16th and a half at 145 BPM).
    set(Linkable::glide, 15.0f + 35.0f * sl);
    set(Linkable::voiceMode, static_cast<float>(choices::VoiceMode::legato));
    set(Linkable::release, 25.0f + 60.0f * sl);
    out.slideUse = 1.0f;

    // Dirt: the drive after the filter, a little into the filter, a touch of delay.
    // rc.2: the Boost adds up to +24 dB of mid-focused pre-gain.
    // rc.4: the Distortion unit does the dirt (Saar: the drive was "hardly enough"). Dirt blends
    // it in over the first half and turns its Drive from +6 to +40 dB; the old Drive stays a
    // touch of tube warmth underneath, and its Boost is left to the knob.
    set(Linkable::driveAmount, 0.05f + 0.25f * d);
    set(Linkable::distDrive, 0.15f + 0.85f * d);
    set(Linkable::distMix, juce::jmin(1.0f, d * 2.0f));
    set(Linkable::filterDrive, 0.05f + 0.60f * d);
    set(Linkable::delayMix, 0.25f * d);

    // Dirt's auto level follows average power. Reserve peak headroom separately
    // above the usual Accent and Squelch settings. The second rise follows the
    // resonant filter near self-oscillation. No change to the drive or envelope.
    const float strong = juce::jmax(0.0f, (a - 0.55f) / 0.45f);
    const float edge = juce::jmax(0.0f, (q - 0.65f) / 0.35f);
    out.trimDb = -2.5f * (d - 0.5f) - 2.0f * (a - 0.5f);
    // With the filter wide open at the other end, the full saw also reaches the pedal.
    const float open = juce::jmax(0.0f, 1.0f - 2.0f * q);
    out.trimDb -= 3.0f * strong + 5.75f * edge * edge + open * open;
    out.driftCents = 1.5f; // a 303 holds its tune well
    return out;
}

// Lead's Factors (v1.4), as bit masks. The recipe behind them (Saws: the triumph-lead recipe, in
// the design doc): a bright detuned saw stack with an octave layer, an open filter, a pluck that
// can turn into a held note, delayed vibrato and glide, and a ping-pong delay into a hall.
constexpr std::uint8_t saws = 1u << 0;
constexpr std::uint8_t bite = 1u << 1;
constexpr std::uint8_t leadShape = 1u << 2;
constexpr std::uint8_t expression = 1u << 3;
constexpr std::uint8_t space = 1u << 4;

std::uint8_t leadDriversOf(Linkable linkable) noexcept
{
    switch (linkable)
    {
    case Linkable::osc1Voices:
    case Linkable::osc1Detune:
    case Linkable::osc1Width:
    case Linkable::osc2Level:
        return saws;
    case Linkable::cutoff:
    case Linkable::resonance:
    case Linkable::filterDrive:
    case Linkable::driveAmount:
    case Linkable::accent: // rc.2: accents hit harder as the lead gets more aggressive
        return bite;
    case Linkable::envAmount:
    case Linkable::attack:
    case Linkable::decay:
    case Linkable::sustain:
    case Linkable::release:
    case Linkable::filterEnvDecay:
    case Linkable::filterEnvSustain:
        return leadShape;
    case Linkable::glide:
    case Linkable::vibratoDepth:
    case Linkable::vibratoDelay:
        return expression;
    case Linkable::delayMix:
    case Linkable::delayFeedback:
    case Linkable::reverbMix:
    case Linkable::reverbSize:
        return space;
    // The voice mode (poly by default, Saar 2026-12-07), sub, mobile, accent and the
    // Distortion are the Lead sound's own.
    case Linkable::voiceMode:
    case Linkable::subLevel:
    case Linkable::mobile:
    case Linkable::driveBoost:
    case Linkable::distDrive:
    case Linkable::distMix:
    case Linkable::noiseLevel:
    case Linkable::chorusMix:
    case Linkable::vowelPosition:
    case Linkable::vowelMix:
    case Linkable::reverbShimmer:
    case Linkable::count:
        break;
    }
    return 0;
}

Derived evaluateLead(const Inputs& in) noexcept
{
    const float s = juce::jlimit(0.0f, 1.0f, in.factors[0]);  // Saws
    const float b = juce::jlimit(0.0f, 1.0f, in.factors[1]);  // Bite
    const float sh = juce::jlimit(0.0f, 1.0f, in.factors[2]); // Shape
    const float x = juce::jlimit(0.0f, 1.0f, in.factors[3]);  // Expression
    const float sp = juce::jlimit(0.0f, 1.0f, in.factors[4]); // Space

    Derived out;
    auto set = [&out](Linkable l, float v) { out.values[static_cast<size_t>(l)] = v; };

    // Saws: one saw, then 3 voices by 30%, 5 to 7 by 70%, 10 at full, the detune and the stereo
    // width opening with them; past 30% Osc 2 (an octave up) fades in to half level: the
    // "triumph". The Smooth unison keeps the low end one steady voice at every count.
    const float voices = s < 0.3f   ? 1.0f + 2.0f * s / 0.3f
                         : s < 0.7f ? 3.0f + 4.0f * (s - 0.3f) / 0.4f
                                    : 7.0f + 3.0f * (s - 0.7f) / 0.3f;
    set(Linkable::osc1Voices, std::round(voices));
    set(Linkable::osc1Detune, 6.0f + 22.0f * s);
    set(Linkable::osc1Width, 0.3f + 0.7f * s);
    set(Linkable::osc2Level, 0.5f * juce::jmax(0.0f, s - 0.3f) / 0.7f);

    // Bite: the filter opens from a soft 800 Hz to about 11 kHz (the genre sets where it
    // starts), with a little resonance, filter drive and tube drive for edge.
    const float base = in.genre == choices::Genre::melodicTechno ? 600.0f
                       : in.genre == choices::Genre::trance      ? 1000.0f
                                                                 : 800.0f;
    set(Linkable::cutoff, juce::jlimit(20.0f, 20000.0f, base * std::exp2(3.8f * b)));
    set(Linkable::resonance, 0.08f + 0.30f * b);
    set(Linkable::filterDrive, 0.05f + 0.30f * b);
    set(Linkable::driveAmount, 0.35f * b);
    set(Linkable::accent, 0.35f + 0.65f * b);

    // Shape: from a pluck (fast 16th runs) to a held note (long climax notes); a pluck gets more of
    // the filter envelope so each note speaks.
    set(Linkable::attack, 1.0f + 8.0f * sh * sh);
    set(Linkable::decay, 120.0f + 900.0f * sh);
    set(Linkable::sustain, 0.15f + 0.85f * sh);
    set(Linkable::release, 80.0f + 500.0f * sh);
    set(Linkable::envAmount, 0.45f - 0.25f * sh);
    set(Linkable::filterEnvDecay, 150.0f + 800.0f * sh);
    set(Linkable::filterEnvSustain, 0.20f + 0.60f * sh);

    // Expression: delayed vibrato (deeper and sooner as it rises) and glide between notes.
    set(Linkable::vibratoDepth, 22.0f * x);
    set(Linkable::vibratoDelay, 450.0f - 200.0f * x);
    // Glide is a time constant: 27 ms at full arrives in about 80 ms (the recipe's 40 to 80 ms).
    set(Linkable::glide, 27.0f * juce::jmax(0.0f, x - 0.15f) / 0.85f);

    // Space: ping-pong delay into a hall (with Mix as Blend, these are dry/wet amounts).
    const float spaceLean = in.genre == choices::Genre::melodicTechno ? 0.1f : 0.0f;
    set(Linkable::delayMix, juce::jmin(1.0f, 0.10f + 0.40f * sp + spaceLean));
    set(Linkable::delayFeedback, 0.25f + 0.30f * sp);
    set(Linkable::reverbMix, 0.08f + 0.35f * sp);
    set(Linkable::reverbSize, 0.45f + 0.40f * sp);

    // More saws (the octave layer), more bite and longer notes sound louder: pull the level back.
    // Measured: Bite alone moved the level about 11 dB, Saws about 2.
    out.trimDb = -2.0f * (s - 0.5f) - 10.0f * (b - 0.5f) - 1.5f * (sh - 0.5f);
    return out;
}

// Pad's Factors (v1.5), as bit masks. The recipe (design doc, "v1.5 Pad: the divine-pad recipe"):
// a detuned saw stack with an octave-up layer, a 12 dB low-pass, the string machine's ensemble, a
// vowel filter that turns the strings into a choir and then into air, breath noise, a tempo-timed
// swell and a long bright hall with a shimmer.
constexpr std::uint8_t tone = 1u << 0;
constexpr std::uint8_t width = 1u << 1;
constexpr std::uint8_t movement = 1u << 2;
constexpr std::uint8_t swell = 1u << 3;
constexpr std::uint8_t padSpace = 1u << 4;

std::uint8_t padDriversOf(Linkable linkable) noexcept
{
    switch (linkable)
    {
    case Linkable::cutoff: // rc.2: Movement sweeps it on a loop
        return tone | movement;
    case Linkable::vowelPosition:
        return tone | movement;
    case Linkable::vowelMix:
    case Linkable::noiseLevel:
    case Linkable::osc2Level:
    case Linkable::subLevel: // rc.2: the cellos, an octave down
        return tone;
    case Linkable::osc1Voices:
    case Linkable::osc1Detune:
    case Linkable::osc1Width:
    case Linkable::chorusMix:
        return width;
    case Linkable::attack:
    case Linkable::release:
        return swell;
    case Linkable::reverbMix:
    case Linkable::reverbSize:
    case Linkable::reverbShimmer:
    case Linkable::delayMix:
    case Linkable::delayFeedback:
        return padSpace;
    // The rest is the Pad sound's own (its Init): a held amp, no filter envelope, poly.
    case Linkable::resonance:
    case Linkable::envAmount:
    case Linkable::decay:
    case Linkable::sustain:
    case Linkable::filterEnvDecay:
    case Linkable::filterEnvSustain:
    case Linkable::filterDrive:
    case Linkable::glide:
    case Linkable::voiceMode:
    case Linkable::mobile:
    case Linkable::accent:
    case Linkable::driveAmount:
    case Linkable::driveBoost:
    case Linkable::distDrive:
    case Linkable::distMix:
    case Linkable::vibratoDepth:
    case Linkable::vibratoDelay:
    case Linkable::count:
        break;
    }
    return 0;
}

Derived evaluatePad(const Inputs& in) noexcept
{
    const float t = juce::jlimit(0.0f, 1.0f, in.factors[0]);  // Tone
    const float w = juce::jlimit(0.0f, 1.0f, in.factors[1]);  // Width
    const float m = juce::jlimit(0.0f, 1.0f, in.factors[2]);  // Movement
    const float sw = juce::jlimit(0.0f, 1.0f, in.factors[3]); // Swell
    const float sp = juce::jlimit(0.0f, 1.0f, in.factors[4]); // Space

    Derived out;
    auto set = [&out](Linkable l, float v) { out.values[static_cast<size_t>(l)] = v; };

    // Tone, the character axis. 0: warm strings (the saws through the ensemble, darker). Toward
    // the middle the vowel filter comes in on "ah" with a breath of noise: a choir. At the top the
    // vowel opens to "ee", the filter and the octave layer brighten and the breath grows: air.
    const float genreTone = in.genre == choices::Genre::melodicTechno ? 0.8f
                            : in.genre == choices::Genre::trance      ? 1.15f
                                                                      : 1.0f;
    set(Linkable::cutoff, juce::jlimit(20.0f, 20000.0f, genreTone * 1800.0f * std::exp2(2.5f * t)));
    set(Linkable::vowelMix,
        0.85f * juce::jlimit(0.0f, 1.0f, (t - 0.1f) / 0.4f) - 0.8f * juce::jmax(0.0f, t - 0.5f));
    set(Linkable::vowelPosition, t <= 0.5f ? 0.3f + 0.4f * t : 0.5f + 0.9f * (t - 0.5f));
    set(Linkable::noiseLevel, 0.02f + 0.14f * t);
    set(Linkable::osc2Level, 0.15f + 0.45f * t);
    // rc.2 (Saar: not full enough, hardly any bass): the sub an octave down under every note, the
    // recipe's "cellos": the body of the strings, thinning as the tone rises into air.
    set(Linkable::subLevel, 0.45f - 0.30f * t);

    // Width: Smooth unison from 3 voices to 7, stereo spread opening with it, the ensemble deeper
    // into the mix. rc.2 (Saar: Width sounded dirty): the width comes from the spread, not from
    // detune; the detune stays in the lush pad range (4 to 14 cents). Low mono keeps the lows centred.
    set(Linkable::osc1Voices, std::round(3.0f + 4.0f * w));
    set(Linkable::osc1Detune, 4.0f + 10.0f * w);
    set(Linkable::osc1Width, 0.3f + 0.7f * w);
    set(Linkable::chorusMix, 0.3f + 0.4f * w);

    // Movement (rc.2, Saar: flat, or a looping envelope shape): 0 is still; turning it up sweeps
    // the filter (and the vowel with it) from where Tone sets it toward the top of the travel and
    // back, a smooth rise and fall over the cycle chosen under the fader (1 to 8 bars), locked to
    // the song's bars. The engine applies it on the song grid, so an export plays what was heard.
    out.sweep = m;

    // Swell: attack and release in beats, so a swell fills a bar or two at any tempo.
    const auto beatMs = static_cast<float>(60000.0 / juce::jmax(40.0, in.bpm));
    set(Linkable::attack, juce::jlimit(0.0f, 10000.0f, 5.0f + sw * sw * 8.0f * beatMs));
    set(Linkable::release, juce::jlimit(5.0f, 20000.0f, beatMs * (0.5f + 7.5f * sw)));

    // Space: a long, bright hall from close to vast, the shimmer rising past the middle, and a
    // soft quarter-note echo under it (Mix as Blend: dry/wet amounts).
    set(Linkable::reverbMix, 0.15f + 0.45f * sp);
    set(Linkable::reverbSize, 0.45f + 0.50f * sp);
    set(Linkable::reverbShimmer, 0.7f * juce::jmax(0.0f, sp - 0.4f) / 0.6f);
    set(Linkable::delayMix, 0.05f + 0.20f * sp);
    set(Linkable::delayFeedback, 0.30f + 0.25f * sp);

    out.trimDb = 0.0f;     // set from measurement
    out.driftCents = 3.0f; // a little analog drift per note
    return out;
}

} // namespace

std::uint8_t driversOf(choices::Element element, Linkable linkable) noexcept
{
    if (element == choices::Element::kick)
        return 0; // v1.8: the Kick has no Factors
    if (element == choices::Element::acid)
        return acidDriversOf(linkable);
    if (element == choices::Element::lead)
        return leadDriversOf(linkable);
    if (element == choices::Element::pad)
        return padDriversOf(linkable);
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
    case Linkable::accent: // v1.2: Bassline's Factors leave these alone
    case Linkable::driveAmount:
    case Linkable::delayMix:
    case Linkable::driveBoost:
    case Linkable::distDrive:
    case Linkable::distMix:
    case Linkable::osc1Voices:
    case Linkable::osc1Detune:
    case Linkable::osc1Width:
    case Linkable::osc2Level:
    case Linkable::delayFeedback:
    case Linkable::reverbMix:
    case Linkable::reverbSize:
    case Linkable::vibratoDepth:
    case Linkable::vibratoDelay:
    case Linkable::noiseLevel:
    case Linkable::chorusMix:
    case Linkable::vowelPosition:
    case Linkable::vowelMix:
    case Linkable::reverbShimmer:
    case Linkable::count:
        break;
    }
    return 0;
}

float evolveOctaves(double ppq, float amount, int which) noexcept
{
    // A slow, smooth wander between -1 and 1 along the song (two sines whose periods never line
    // up) over 8 to 32 bars, faster as Evolve rises: up to about an octave of cutoff (which 0)
    // and a doubling of decay (which 1) at full. A function of the song position alone.
    if (amount <= 0.0f)
        return 0.0f;
    const double period = (32.0 - 24.0 * amount) * (which == 0 ? 1.0 : 1.3);
    const double offset = which == 0 ? 0.0 : 0.21;
    const double bars = ppq / 4.0;
    const auto w = static_cast<float>(
        0.6 * std::sin(juce::MathConstants<double>::twoPi * (bars / period + offset)) +
        0.4 * std::sin(juce::MathConstants<double>::twoPi * (bars / (period * 1.618) + 0.37 + offset)));
    return amount * (which == 0 ? 1.1f : 0.9f) * w;
}

float sweepAt(double ppq, double bars) noexcept
{
    const double cycle = ppq / (4.0 * juce::jmax(0.25, bars));
    const double phase = cycle - std::floor(cycle);
    return static_cast<float>(0.5 - 0.5 * std::cos(juce::MathConstants<double>::twoPi * phase));
}

Derived evaluate(const Inputs& in) noexcept
{
    if (in.element == choices::Element::acid)
        return evaluateAcid(in);
    if (in.element == choices::Element::lead)
        return evaluateLead(in);
    if (in.element == choices::Element::pad)
        return evaluatePad(in);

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
    return d;
}

juce::String describe(const Inputs& in)
{
    if (in.element == choices::Element::pad)
    {
        const float t = in.factors[0], w = in.factors[1], m = in.factors[2], sw = in.factors[3],
                    sp = in.factors[4];
        const juce::String toneWord = t < 0.3f ? "Warm string" : t < 0.7f ? "Choir" : "Angelic air";
        juce::String genreWords;
        switch (in.genre)
        {
        case choices::Genre::goa:
            genreWords = " Goa pad";
            break;
        case choices::Genre::melodicTechno:
            genreWords = " techno pad";
            break;
        case choices::Genre::trance:
            genreWords = " trance pad";
            break;
        }
        const juce::String widthWord = w > 0.65f ? ", wide" : w < 0.25f ? ", narrow" : "";
        const juce::String movementWord = m > 0.5f ? ", breathing" : "";
        const juce::String swellWord = sw > 0.6f ? ", swelling" : sw < 0.15f ? ", instant" : "";
        const juce::String spaceWord = sp > 0.7f ? ", vast" : "";
        return toneWord + genreWords + widthWord + movementWord + swellWord + spaceWord;
    }
    if (in.element == choices::Element::lead)
    {
        const float s = in.factors[0], b = in.factors[1], sh = in.factors[2], x = in.factors[3],
                    sp = in.factors[4];
        const juce::String sawWord = s > 0.7f ? "Huge supersaw" : s < 0.3f ? "Single-saw" : "Detuned";
        const juce::String biteWord = b > 0.65f ? ", bright" : b < 0.3f ? ", soft" : "";
        juce::String genreWords;
        switch (in.genre)
        {
        case choices::Genre::goa:
            genreWords = " Goa lead";
            break;
        case choices::Genre::melodicTechno:
            genreWords = " techno lead";
            break;
        case choices::Genre::trance:
            genreWords = " trance lead";
            break;
        }
        const juce::String shapeWord = sh < 0.3f ? ", plucked" : sh > 0.7f ? ", held" : "";
        const juce::String expressionWord = x > 0.5f ? ", singing" : "";
        const juce::String spaceWord = sp > 0.65f ? ", far away" : "";
        return sawWord + biteWord + genreWords + shapeWord + expressionWord + spaceWord;
    }
    if (in.element == choices::Element::acid)
    {
        const float q = in.factors[0], a = in.factors[1], sl = in.factors[2], d = in.factors[3];
        const juce::String squelchWord = q > 0.6f ? "Squelchy" : q < 0.35f ? "Muted" : "Rubbery";
        const juce::String accentWord = a > 0.6f ? ", jumping" : a < 0.3f ? ", even" : ", accented";
        juce::String genreWords;
        switch (in.genre)
        {
        case choices::Genre::goa:
            genreWords = " Goa acid";
            break;
        case choices::Genre::melodicTechno:
            genreWords = " techno acid";
            break;
        case choices::Genre::trance:
            genreWords = " trance acid";
            break;
        }
        const juce::String slideWord = sl > 0.6f ? ", gliding" : sl < 0.1f ? ", staccato" : "";
        const juce::String dirtWord = d > 0.6f ? ", overdriven" : "";
        return squelchWord + accentWord + genreWords + slideWord + dirtWord;
    }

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
