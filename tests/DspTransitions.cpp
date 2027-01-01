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

void runChecks(int rate)
{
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
