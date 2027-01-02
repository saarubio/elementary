#include "dsp/Engine.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

namespace elementary::dsp
{
namespace
{
int failures = 0;

void expect(bool ok, const char* check, int rate)
{
    if (!ok)
    {
        std::cerr << rate << " Hz, failed " << check << '\n';
        ++failures;
    }
}

using Samples = std::vector<float>;

float peak(const Samples& samples)
{
    float result = 0.0f;
    for (const float x : samples)
        result = std::max(result, std::abs(x));
    return result;
}

struct Render
{
    explicit Render(int sampleRate, int size = 333)
        : rate(sampleRate)
        , block(size)
    {
        engine.prepare(rate);
        settings.osc1.level = 1.0f;
        settings.osc1.wave = choices::OscWave::sine;
        settings.ampAttackMs = 1.0f;
        settings.ampSustain = 1.0f;
        settings.ampReleaseMs = 5.0f;
        settings.keyTrack = settings.envAmount = settings.resonance = 0.0f;
        settings.cutoffHz = 19000.0f;
        settings.filterType = choices::FilterType::svfLowPass;
        settings.lowMonoHz = 0.0f;
    }

    enum class Event
    {
        none,
        on,
        off,
        kick
    };

    Samples run(int count, Event event = Event::none)
    {
        Samples result;
        for (int done = 0; done < count; done += block)
        {
            const int num = std::min(block, count - done);
            juce::AudioBuffer<float> audio(2, num);
            juce::MidiBuffer midi;
            KickTriggers hits;
            if (done == 0)
            {
                if (event == Event::on)
                    midi.addEvent(juce::MidiMessage::noteOn(1, 69, 1.0f), 0);
                if (event == Event::off)
                    midi.addEvent(juce::MidiMessage::noteOff(1, 69), 0);
                if (event == Event::kick)
                    hits.add(0);
            }
            engine.process(audio, midi, settings, {120.0, 2.0 * position / rate, true}, hits);
            position += num;
            for (int i = 0; i < num; ++i)
                for (int c = 0; c < 2; ++c)
                {
                    const float x = audio.getSample(c, i);
                    expect(std::isfinite(x), "finite output", rate);
                    result.push_back(x);
                }
        }
        return result;
    }

    Engine engine;
    EngineSettings settings;
    int rate, block, position = 0;
};

using Event = Render::Event;

void attack(int rate, bool kick)
{
    Render cold(rate), warm(rate);
    auto& s = cold.settings;
    s.kick.on = kick;
    s.driveAmount = 0.17f;
    s.mobileAmount = 0.4f;
    s.distMix = 0.7f;
    s.delayMix = 0.35f;
    s.reverbMix = 0.15f;
    s.eqLowDb = 3.0f;
    warm.settings = s;
    warm.run(rate / 10);
    const auto event = kick ? Event::kick : Event::on;
    const int length = rate / 20;
    const auto reference = warm.run(length, event);
    expect(peak(reference) > 0.01f, "attack reference audible", rate);
    expect(cold.run(length, event) == reference, kick ? "kick attack" : "synth attack", rate);

    cold.settings.gainDb = -24.0f;
    cold.run(rate / 10);
    cold.engine.reset();
    cold.settings = warm.settings;
    expect(cold.run(length, event) == reference, "attack after reset", rate);

    if (!kick)
    {
        cold.settings.gainDb = -48.0f;
        expect(peak(cold.run(rate / 100)) > 0.005f, "live master still glides", rate);
        cold.run(rate / 20);
        expect(peak(cold.run(64)) <= 1.0e-8f, "master reaches silence", rate);
    }
}

void tails(int rate, bool echo)
{
    Render render(rate);
    auto& s = render.settings;
    s.eqMode = choices::EqMode::tone;
    s.delayBeats = 0.5;
    s.delayFeedback = 0.0f;
    s.reverbPreDelayMs = 100.0f;
    s.reverbShimmer = 0.5f;
    s.spaceDuck = 0.0f;
    auto& mix = echo ? s.delayMix : s.reverbMix;
    mix = 0.5f;
    render.run(rate / 10);
    expect(peak(render.run(rate / 20, Event::on)) > 0.01f, "tail input audible", rate);
    render.run(rate / 20, Event::off);
    mix = 0.0f;
    render.run(rate / 2);
    mix = 0.5f;
    expect(peak(render.run(rate / 2)) < 1.0e-7f, echo ? "no stale delay" : "no stale plate", rate);
    mix = 1.0f;
    render.run(rate / 20, Event::on);
    render.run(rate / 20, Event::off);
    expect(peak(render.run(rate / 3)) > 0.0001f, "effect works after bypass", rate);
}

Samples distortion(int rate, int block)
{
    Render render(rate, block);
    render.settings.eqMode = choices::EqMode::tone;
    render.run(rate / 10);
    const auto dry = render.run(rate / 5, Event::on);
    render.settings.distMix = 0.0006f;
    auto result = render.run(rate / 10);
    float largestJump = std::abs(result[0] - dry[dry.size() - 2]);
    for (size_t i = 2; i < result.size(); ++i)
        largestJump = std::max(largestJump, std::abs(result[i] - result[i - 2]));
    // At 440 Hz the dry sine steps by at most peak * 2pi * 440 / rate.
    expect(largestJump < peak(dry) * 1.5 * juce::MathConstants<double>::twoPi * 440.0 / rate,
           "no discontinuity entering distortion", rate);
    for (const float mix : {0.7f, 0.0f, 0.5f, 0.0f})
    {
        render.settings.distMix = mix;
        const auto segment = render.run(rate / 10);
        result.insert(result.end(), segment.begin(), segment.end());
    }
    return result;
}

void stereoEffects(int rate)
{
    const int count = rate / 2;
    const auto size = static_cast<size_t>(count);
    Samples l(size), r(size), wetL(size), wetR(size), duck(size, 1.0f);
    EchoDelay delay;
    delay.prepare(rate, 1.0);
    l[0] = 1.0f;
    r[0] = -1.0f;
    delay.process(l.data(), r.data(), wetL.data(), wetR.data(), count, 0.1, 0.0f, 1.0f, false, duck.data());
    const auto repeat = static_cast<size_t>(rate / 10);
    expect(wetL[repeat] > 0.8f && std::abs(wetR[repeat] + wetL[repeat]) < 1.0e-7f,
           "straight delay keeps side", rate);
    expect(juce::exactlyEqual(wetL[repeat - 1], 0.0f), "echo starts on time", rate);

    PlateReverb plate;
    plate.prepare(rate);
    wetL.assign(size, 0.0f);
    wetR.assign(size, 0.0f);
    plate.process(l.data(), r.data(), wetL.data(), wetR.data(), count, 0.6f, 0.3f, 20.0f, 1.0f, duck.data());
    expect(peak(wetL) > 0.001f && peak(wetR) > 0.001f, "side reaches plate", rate);

    delay.reset();
    wetL.assign(size, 0.0f);
    wetR.assign(size, 0.0f);
    r[0] = 1.0f;
    delay.process(l.data(), r.data(), wetL.data(), wetR.data(), count, 0.1, 0.6f, 1.0f, true, duck.data());
    expect(wetL[repeat] > 0.8f && juce::exactlyEqual(wetR[repeat], 0.0f) && wetR[repeat * 2] > 0.01f,
           "ping-pong alternates left then right", rate);

    StereoChorus chorus;
    chorus.prepare(rate);
    chorus.process(l.data(), r.data(), count, 0.5f, 0.75f, 1.0f, choices::ChorusMode::chorus);
    expect(peak(l) > 0.4f && peak(r) > 0.4f && l != r, "mono chorus opens in stereo", rate);
    chorus.reset();
    l.assign(size, 0.0f);
    r.assign(size, 0.0f);
    l[0] = 1.0f;
    chorus.process(l.data(), r.data(), count, 0.7f, 0.6f, 1.0f, choices::ChorusMode::ensemble);
    expect(peak(l) > 0.02f && juce::exactlyEqual(peak(r), 0.0f), "ensemble preserves a hard pan", rate);
}

void voiceMotion(int rate)
{
    UnisonOscillator osc;
    osc.prepare(2.0 * rate);
    OscillatorSettings patch;
    patch.wave = choices::OscWave::sine;
    juce::Random random(1234);
    osc.configure(patch);
    osc.resetPhases(random, true, 0.0);
    const auto increment = 55.0f / static_cast<float>(rate);
    float l = 0.0f, r = 0.0f;
    for (int i = 0; i < rate / 7; ++i)
        osc.next(increment, 0.0f, l, r);
    float jump = 0.0f;
    for (const int voices : {10, 2, 7, 3, 1})
    {
        patch.voices = voices;
        osc.configure(patch);
        for (int i = 0; i < rate / 10; ++i)
        {
            const float previous = l;
            osc.next(increment, 0.0f, l, r);
            jump = std::max(jump, std::abs(l - previous));
        }
    }
    expect(jump < 2000.0f / static_cast<float>(rate), "smooth unison count changes", rate);

    Render sub(rate);
    auto& s = sub.settings;
    s.osc1.level = 0.0f;
    s.subLevel = 1.0f;
    s.subThroughFilter = false;
    s.osc1.wave = choices::OscWave::saw;
    s.osc1.phase = 0.49999f;
    const auto first = sub.run(rate / 20, Event::on);
    sub.engine.reset(); // compare with identical filter history, including the output DC blocker
    s.osc1.phase = 0.50001f;
    const auto second = sub.run(rate / 20, Event::on);
    float error = 0.0f;
    for (size_t i = 0; i < first.size(); ++i)
        error = std::max(error, std::abs(first[i] - second[i]));
    expect(peak(first) > 0.01f && error < 0.0001f, "sub continuous across saw wrap", rate);

    const auto middle = oscillatorBalance(1.0f, 0.0f, 0.5f);
    expect(std::abs(middle[0] * middle[0] + middle[1] * middle[1] - 1.0f) < 1.0e-5f,
           "oscillator midpoint power", rate);
    const auto resting = oscillatorBalance(0.7f, 0.2f, 0.0f);
    expect(std::abs(resting[0] - 0.49f) < 1.0e-6f && std::abs(resting[1] - 0.04f) < 1.0e-6f,
           "resting balance", rate);
}

Samples automate(int rate, int block)
{
    Render render(rate, block);
    render.position = 17; // start between two control grid boundaries
    auto& s = render.settings;
    s.osc1.level = 0.8f;
    s.osc2.level = 0.2f;
    s.osc2.semitones = 7;
    s.subLevel = 0.2f;
    s.padVowelSweep = 0.9f;
    s.vowelMix = 0.65f;
    s.distMix = 0.4f;
    s.chorusMix = 0.5f;
    s.delayMix = 0.35f;
    s.reverbMix = 0.3f;
    auto& m = s.modulators[0];
    m.type = modulation::Type::lfo;
    m.lfo.shape = choices::LfoShape::sampleAndHold;
    m.lfo.flow = true;
    m.lfo.beats = 0.125;
    s.routes[0] = {1, modulation::destination::oscMix, 0.7f, 0.0f};
    auto result = render.run(rate / 8, Render::Event::on);
    for (int step = 0; step < 6; ++step)
    {
        const bool odd = step % 2 == 1;
        s.osc1.voices = odd ? 1 : 7;
        s.osc1.width = odd ? 0.3f : 0.9f;
        s.subThroughFilter = odd;
        s.distType = static_cast<choices::DistType>(step);
        s.chorusMode = odd ? choices::ChorusMode::ensemble : choices::ChorusMode::chorus;
        s.chorusMix = step == 2 ? 0.0f : 0.6f;
        s.delayBeats = odd ? 0.125 : 0.25;
        s.delayPingPong = odd;
        s.reverbSize = odd ? 0.4f : 0.8f;
        const auto part = render.run(rate / 20);
        result.insert(result.end(), part.begin(), part.end());
    }
    return result;
}

void modulation(int rate)
{
    const auto random = choices::LfoShape::sampleAndHold;
    const auto point = [](double beat, size_t slot)
    { return Lfo::rawAt(beat, 1.0, random, 0.0, true, slot); };
    expect(std::abs(point(-1.00001, 2) - point(-0.99999, 2)) < 1.0e-5f, "smooth random boundary", rate);
    expect(std::abs(point(2.3, 1) - point(2.3, 2)) > 1.0e-4f, "independent Flow curves", rate);
    Lfo lfo;
    lfo.setSampleRate(rate);
    lfo.valueAt(2.0, 1.0, random, 0.0, true, 1);
    lfo.reset();
    expect(std::abs(lfo.valueAt(1.75, 1.0, random, 0.0, true, 2) - point(1.75, 2)) < 1.0e-6f,
           "reset clears LFO", rate);

    const auto reference = automate(rate, 333);
    expect(peak(reference) > 0.01f, "automation fixture audible", rate);
    expect(reference == automate(rate, 64), "automation block invariance", rate);
}

void levelAndTiming(int rate)
{
    factors::Inputs acid;
    acid.element = choices::Element::acid;
    expect(std::abs(factors::evaluate(acid).trimDb - 0.275f) < 1.0e-5f, "Acid Init trim", rate);
    acid.factors = {1.0f, 1.0f, 0.3f, 0.5f, 0.4f};
    expect(factors::evaluate(acid).trimDb > -2.0f, "hot Acid is not turned down", rate);

    // Its peaks stop at full scale instead, softly (Gain at its default, -6 dB).
    Render hot(rate);
    hot.settings.element = choices::Element::acid;
    hot.settings.gainDb = -6.0f;
    hot.settings.factorTrimDb = 12.0f;
    const float hotPeak = peak(hot.run(rate / 8, Event::on));
    expect(hotPeak > 0.7f && hotPeak <= 1.0f, "hot Acid peak ceiling", rate);

    Envelope env;
    env.setSampleRate(rate);
    env.setParameters(0.0f, 10000.0f, 0.8f, 20000.0f);
    env.noteOn();
    expect(env.next() >= 0.999999f, "zero attack", rate);
    for (int i = 0; i < rate * 10 + 1; ++i)
        env.next();
    expect(std::abs(env.current() - 0.8f) < 1.0e-6f, "long decay reaches sustain", rate);
    env.setParameters(0.0f, 10000.0f, 0.1f, 20000.0f);
    expect(env.next() > 0.78f, "sustain edit slews", rate);
    env.noteOff();
    for (int i = 0; i < rate * 20 + 2; ++i)
        env.next();
    expect(!env.isActive(), "long release finishes", rate);

    Render render(rate);
    render.settings.gainDb = -48.0f;
    render.settings.factorTrimDb = 5.0f;
    expect(juce::exactlyEqual(peak(render.run(rate / 16, Event::on)), 0.0f), "mute survives positive trim",
           rate);
    render.settings.gainDb = -47.0f;
    render.settings.factorTrimDb = -6.0f;
    expect(peak(render.run(rate / 8)) > 1.0e-6f, "quiet notes survive negative trim", rate);
}

void runChecks(int rate)
{
    levelAndTiming(rate);
    stereoEffects(rate);
    voiceMotion(rate);
    modulation(rate);
    attack(rate, true);
    attack(rate, false);
    tails(rate, true);
    tails(rate, false);
    const auto reference = distortion(rate, 333);
    for (const int block : {64, 512, 4096})
        expect(distortion(rate, block) == reference, "distortion block invariance", rate);

    space::DelayLine line;
    line.allocate(8);
    for (int i = 0; i < 16; ++i)
        line.write(2.0f);
    line.reset();
    line.write(1.0f);
    expect(std::abs(line.read(1.25f) - 0.75f) < 1.0e-7f, "fractional read across reset", rate);
}
} // namespace
} // namespace elementary::dsp

int main()
{
    juce::ScopedNoDenormals noDenormals;
    for (const int rate : {44100, 48000, 96000, 192000})
        elementary::dsp::runChecks(rate);
    return elementary::dsp::failures == 0 ? 0 : 1;
}
