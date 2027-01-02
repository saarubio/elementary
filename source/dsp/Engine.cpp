#include "dsp/Engine.h"

namespace elementary::dsp
{

void Engine::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;

    voices.prepare(sampleRate);
    for (auto& lfo : lfos)
        lfo.setSampleRate(sampleRate);
    for (auto& envelope : envelopes)
        envelope.setSampleRate(sampleRate);
    for (size_t i = 0; i < modSwing.size(); ++i)
    {
        modSwing[i].assign(chunkSize, 0.0f);
        modRaw[i].assign(chunkSize, 0.0f);
    }

    drive.prepare(sampleRate);
    mobile.prepare(sampleRate);
    chorus.prepare(sampleRate);
    biasLeft.setCutoff(5.0, sampleRate);
    biasRight.setCutoff(5.0, sampleRate);
    delay.prepare(sampleRate, 6.0);
    reverb.prepare(sampleRate);
    ducker.prepare(sampleRate, chunkSize);
    equaliser.prepare(sampleRate);
    isolator.prepare(sampleRate);
    distortion.prepare(sampleRate, chunkSize);
    lowMono.prepare(sampleRate);
    lowCut.prepare(sampleRate);
    vowel.prepare(sampleRate);
    gate.prepare(sampleRate);
    duck.prepare(sampleRate);
    roll.prepare(sampleRate);
    fxSplit.prepare(sampleRate);
    fxLowLeft.assign(static_cast<size_t>(chunkSize), 0.0f);
    fxLowRight.assign(static_cast<size_t>(chunkSize), 0.0f);
    fxTopLeft.assign(static_cast<size_t>(chunkSize), 0.0f);
    fxTopRight.assign(static_cast<size_t>(chunkSize), 0.0f);
    masterGain.reset(sampleRate, 0.05);
    acidCeiling.reset(sampleRate, 0.05);
    kick.prepare(sampleRate);
    kickDucker.prepare(sampleRate);
    kickBuffer.assign(chunkSize, 0.0f);
    lowsCoefficient =
        static_cast<float>(1.0 - std::exp(-juce::MathConstants<double>::twoPi * 150.0 / sampleRate));
    averageCoefficient = static_cast<float>(1.0 - std::exp(-1.0 / (0.012 * sampleRate))); // about 12 ms
    accentCoefficient = static_cast<float>(1.0 - std::exp(-1.0 / (0.002 * sampleRate)));

    for (auto* v : {&left, &right, &dryLeft, &dryRight, &wetLeft, &wetRight, &accentGain, &accentWeight,
                    &modCutoff, &modPitch, &modOscMix, &modWidth, &modVolume})
        v->assign(chunkSize, 0.0f);

    reset();
}

void Engine::reset() noexcept
{
    firstChunk = true;
    voices.reset();
    accentSmoothed = 1.0f;
    lastDelayMix = lastReverbMix = 0.0f;
    noteStartPpq = 0.0;
    lastVelocity = 0.8f;
    for (auto& lfo : lfos)
        lfo.reset();
    expectedSongSample = -1000;
    routeState.fill(0.0f);
    routeKey.fill(-1);
    for (auto& envelope : envelopes)
        envelope.reset();
    heldNotes = 0;
    drive.reset();
    mobile.reset();
    chorus.reset();
    biasLeft.reset();
    biasRight.reset();
    delay.reset();
    reverb.reset();
    ducker.reset();
    equaliser.reset();
    isolator.reset();
    distortion.reset();
    lowMono.reset();
    lowCut.reset();
    vowel.reset();
    gate.reset();
    duck.reset();
    roll.reset();
    fxSplit.reset();
    kick.reset();
    kickDucker.reset();
}

void Engine::process(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                     const EngineSettings& settings, const Transport& transport, const KickTriggers& kicks,
                     juce::AudioBuffer<float>* kickOutput) noexcept
{
    if (!settings.kick.on)
    {
        kick.reset(); // another element: it stops at once
        scope.position.store(-1.0f, std::memory_order_relaxed);
        sinceKick = -1;
    }
    if (!settings.dip.on)
        kickDucker.reset();
    int nextKick = 0;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    const double ppqPerSample = transport.bpm / 60.0 / sampleRate;

    // The endpoint belongs to the Gain knob. A Factor trim must neither unmute
    // that endpoint nor silence a quiet patch just above it.
    const float gainTarget = settings.gainDb <= -48.0f
                                 ? 0.0f
                                 : juce::Decibels::decibelsToGain(settings.gainDb + settings.factorTrimDb);
    // Acid's peak ceiling: full scale with Gain at its default (-6 dB), and it moves with Gain,
    // so Gain changes the level and never the tone.
    const float ceilingTarget = juce::Decibels::decibelsToGain(settings.gainDb + 6.0f, -42.0f);
    if (firstChunk)
    {
        masterGain.setCurrentAndTargetValue(gainTarget);
        acidCeiling.setCurrentAndTargetValue(ceilingTarget);
    }
    else
    {
        masterGain.setTargetValue(gainTarget);
        acidCeiling.setTargetValue(ceilingTarget);
    }

    // v1.1: with routes on knobs, chunks follow a fixed grid in song time (not the host's
    // blocks), so real time and an offline export move the knobs at the same moments.
    const bool onGrid =
        settings.evolveCutoff > 0.0f || settings.evolveDecay > 0.0f || settings.padSweep > 0.0f ||
        settings.padVowelSweep > 0.0f ||
        std::any_of(settings.routes.begin(), settings.routes.end(),
                    [](const RouteSettings& r) {
                        return r.isActive() &&
                               modulation::destinationAt(r.destination).speed == modulation::Speed::perChunk;
                    });
    const auto computed = static_cast<juce::int64>(std::llround(transport.ppqAtStart / ppqPerSample));
    // Steady playback continues the count exactly; a jump (locate, loop) starts it from the position.
    const bool jumped = firstChunk || std::abs(computed - expectedSongSample) > 2;
    songSample = jumped ? computed : expectedSongSample;
    expectedSongSample = songSample + numSamples;

    auto event = midi.cbegin();
    for (int chunkStart = 0, length = 0; chunkStart < numSamples; chunkStart += length)
    {
        const auto cellOffset =
            static_cast<int>(((songSample + chunkStart) % cellSize + cellSize) % cellSize);
        length = juce::jmin(onGrid ? cellSize - cellOffset : chunkSize, numSamples - chunkStart);
        newCell = !onGrid || cellOffset == 0 || (jumped && chunkStart == 0);
        const double ppqAtChunk = transport.ppqAtStart + chunkStart * ppqPerSample;

        std::fill(left.begin(), left.begin() + length, 0.0f);
        std::fill(right.begin(), right.begin() + length, 0.0f);
        std::fill(accentGain.begin(), accentGain.begin() + length, 0.0f);
        std::fill(accentWeight.begin(), accentWeight.begin() + length, 0.0f);
        computeModulation(length, ppqAtChunk, ppqPerSample, settings, midi, chunkStart);

        // Knobs moved by routes: this chunk plays a copy of the settings with them applied.
        const EngineSettings& now =
            applyChunkModulation(length, ppqAtChunk, settings) ? chunkSettings : settings;
        voices.update(now);

        VoiceContext context;
        context.settings = &now;
        context.modulation = {modCutoff.data(), modPitch.data(), modOscMix.data(), modWidth.data(),
                              modVolume.data()};
        context.accentGain = accentGain.data();
        context.accentWeight = accentWeight.data();
        context.cutoffCeiling = choices::cutoffKnob::sweepCeiling(settings.element);

        // Render voices between MIDI events, so every note starts on its exact sample.
        int position = 0;
        for (; event != midi.cend() && (*event).samplePosition < chunkStart + length; ++event)
        {
            const int eventPosition = juce::jlimit(0, length, (*event).samplePosition - chunkStart);
            context.pitchBendSemitones = voices.pitchBendSemitones();
            context.modWheel = voices.modWheelValue();
            voices.render(left.data(), right.data(), position, eventPosition - position, context);
            voices.handle((*event).getMessage());
            position = eventPosition;
        }
        context.pitchBendSemitones = voices.pitchBendSemitones();
        context.modWheel = voices.modWheelValue();
        voices.render(left.data(), right.data(), position, length - position, context);

        // Gate before the effects, so delay and reverb tails ring through the gaps.
        gate.process(left.data(), right.data(), length, ppqAtChunk, ppqPerSample, now.gate);
        applyEffects(length, transport.bpm, now);
        // rc.7, Roll: the three 16ths after each beat rise. After the effects, so the drive does not
        // squash it back (before them, the steps came out -2.0 / +1.4 / +6.9 dB, measured).
        roll.process(left.data(), right.data(), length, ppqAtChunk, ppqPerSample, now.roll);
        duck.process(left.data(), right.data(), length, ppqAtChunk, ppqPerSample, now.duckAmount,
                     now.duckOffsetMs);

        // v1.6 safety net: should a value that is not a number ever get into the sound again (the
        // delay line's read past its end did), silence this chunk and start every unit afresh
        // instead of letting the echo and the reverb ring it out at full scale.
        float sum = 0.0f;
        for (int i = 0; i < length; ++i)
            sum += std::abs(left[static_cast<size_t>(i)]) + std::abs(right[static_cast<size_t>(i)]);
        if (!std::isfinite(sum))
        {
            reset();
            std::fill(left.begin(), left.begin() + length, 0.0f);
            std::fill(right.begin(), right.begin() + length, 0.0f);
        }

        // v1.7: the kick, dry, after the effects (no gate, delay or reverb on it), each hit on its
        // exact sample.
        std::fill(kickBuffer.begin(), kickBuffer.begin() + length, 0.0f);
        // This chunk's hits (v1.8: the Kick element's kicks, or the beats the bass dips on).
        std::array<int, 64> kickStarts{};
        std::array<float, 64> kickGains{};
        int numStarts = 0;
        for (; nextKick < kicks.count && kicks.positions[static_cast<size_t>(nextKick)] < chunkStart + length;
             ++nextKick)
            if (numStarts < static_cast<int>(kickStarts.size()))
            {
                kickStarts[static_cast<size_t>(numStarts)] =
                    juce::jlimit(0, length, kicks.positions[static_cast<size_t>(nextKick)] - chunkStart);
                kickGains[static_cast<size_t>(numStarts++)] = kicks.gains[static_cast<size_t>(nextKick)];
            }
        if (settings.kick.on)
        {
            int at = 0;
            for (int k = 0; k < numStarts; ++k)
            {
                const int hit = kickStarts[static_cast<size_t>(k)];
                kick.render(kickBuffer.data() + at, hit - at, settings.kick);
                kick.trigger(settings.kick, kickGains[static_cast<size_t>(k)]);
                at = hit;
            }
            kick.render(kickBuffer.data() + at, length - at, settings.kick);
        }
        if (settings.dip.on)
        {
            // rc.4: the bass's lows dip on each beat, from its exact sample.
            int at = 0;
            for (int k = 0; k < numStarts; ++k)
            {
                const int hit = kickStarts[static_cast<size_t>(k)];
                kickDucker.process(left.data() + at, right.data() + at, hit - at, settings.dip);
                kickDucker.trigger();
                at = hit;
            }
            kickDucker.process(left.data() + at, right.data() + at, length - at, settings.dip);
        }
        const bool kickApart = kickOutput != nullptr && kickOutput->getNumChannels() > 0;
        const double beatSamples = 60.0 / juce::jmax(20.0, transport.bpm) * sampleRate;
        int startIndex = 0;

        for (int i = 0; i < length; ++i)
        {
            const float gain = masterGain.getNextValue();
            const float kickNow = kickBuffer[static_cast<size_t>(i)] * gain;
            // rc.2: the panel's picture of the beat (before the kick is mixed in).
            if (startIndex < numStarts && kickStarts[static_cast<size_t>(startIndex)] == i)
            {
                ++startIndex;
                sinceKick = 0;
                scopeColumn = -1;
            }
            if (settings.kick.on && sinceKick >= 0)
                captureScope(kickNow,
                             0.5f * (left[static_cast<size_t>(i)] + right[static_cast<size_t>(i)]) * gain,
                             beatSamples);
            if (kickApart)
                for (int c = 0; c < kickOutput->getNumChannels(); ++c)
                    kickOutput->setSample(c, chunkStart + i, kickNow);
            else
            {
                left[static_cast<size_t>(i)] += kickBuffer[static_cast<size_t>(i)];
                right[static_cast<size_t>(i)] += kickBuffer[static_cast<size_t>(i)];
            }
            float outLeft = left[static_cast<size_t>(i)] * gain;
            float outRight = right[static_cast<size_t>(i)] * gain;
            const float ceiling = acidCeiling.getNextValue();
            if (settings.element == choices::Element::acid)
            {
                outLeft = acidPeak(outLeft, ceiling);
                outRight = acidPeak(outRight, ceiling);
            }
            if (numChannels >= 2)
            {
                buffer.setSample(0, chunkStart + i, outLeft);
                buffer.setSample(1, chunkStart + i, outRight);
            }
            else if (numChannels == 1)
            {
                buffer.setSample(0, chunkStart + i, 0.5f * (outLeft + outRight));
            }
        }
    }

    // Any MIDI left (positioned past the block end) is still applied, never dropped.
    for (; event != midi.cend(); ++event)
        voices.handle((*event).getMessage());
}

void Engine::captureScope(float kickSample, float bassSample, double beatSamples) noexcept
{
    // Past two beats without a new kick (the pattern stopped), the picture holds and the
    // playhead goes away.
    if (static_cast<double>(sinceKick) > 2.0 * beatSamples)
    {
        scope.position.store(-1.0f, std::memory_order_relaxed);
        sinceKick = -1;
        return;
    }
    const double where = static_cast<double>(sinceKick++) / beatSamples;
    scope.position.store(static_cast<float>(juce::jmin(1.0, where)), std::memory_order_relaxed);
    if (where >= 1.0)
        return;
    const int column = static_cast<int>(where * KickScope::columns);
    if (column != scopeColumn)
    {
        if (scopeColumn >= 0)
        {
            const auto c = static_cast<size_t>(scopeColumn);
            scope.kickLow[c].store(columnKickLow, std::memory_order_relaxed);
            scope.kickHigh[c].store(columnKickHigh, std::memory_order_relaxed);
            scope.bassLow[c].store(columnBassLow, std::memory_order_relaxed);
            scope.bassHigh[c].store(columnBassHigh, std::memory_order_relaxed);
            // +1: the two push the same way; -1: they cancel. 0 when either is (nearly) silent.
            const double both = std::sqrt(averageKick * averageBass);
            // Only where both carry weight (within 20 dB of each other).
            const bool weighty =
                both > 1.0e-8 && averageBass > 0.01 * averageKick && averageKick > 0.01 * averageBass;
            scope.agreement[c].store(weighty ? static_cast<float>(averageProduct / both) : 0.0f,
                                     std::memory_order_relaxed);
        }
        scopeColumn = column;
        columnKickLow = columnKickHigh = kickSample;
        columnBassLow = columnBassHigh = bassSample;
    }
    columnKickLow = juce::jmin(columnKickLow, kickSample);
    columnKickHigh = juce::jmax(columnKickHigh, kickSample);
    columnBassLow = juce::jmin(columnBassLow, bassSample);
    columnBassHigh = juce::jmax(columnBassHigh, bassSample);
    bassLows1 += lowsCoefficient * (bassSample - bassLows1);
    bassLows2 += lowsCoefficient * (bassLows1 - bassLows2);
    averageProduct += averageCoefficient * (static_cast<double>(kickSample) * bassLows2 - averageProduct);
    averageKick += averageCoefficient * (static_cast<double>(kickSample) * kickSample - averageKick);
    averageBass += averageCoefficient * (static_cast<double>(bassLows2) * bassLows2 - averageBass);
}

void Engine::computeModulation(int length, double ppqAtChunk, double ppqPerSample,
                               const EngineSettings& settings, const juce::MidiBuffer& midi,
                               int chunkStart) noexcept
{
    // Note starts and ends in this chunk: retriggered LFOs restart at a note start, envelopes
    // start there and release when the last held note ends (a few per chunk; extras are skipped).
    struct NoteEvent
    {
        int position;
        bool on;
        float velocity;
    };
    std::array<NoteEvent, 32> events{};
    int numEvents = 0, numNoteStarts = 0, lastStart = -1;
    for (auto it = midi.findNextSamplePosition(chunkStart); it != midi.cend(); ++it)
    {
        const auto metadata = *it;
        const int position = metadata.samplePosition - chunkStart;
        if (position >= length)
            break;
        const auto message = metadata.getMessage();
        const bool on = message.isNoteOn();
        if (position < 0 || !(on || message.isNoteOff() || message.isAllNotesOff()) ||
            numEvents >= static_cast<int>(events.size()))
            continue;
        if (on && numNoteStarts >= 16) // as many note starts as before v1.1
            continue;
        events[static_cast<size_t>(numEvents++)] = {position, on, on ? message.getFloatVelocity() : 0.0f};
        if (on)
        {
            ++numNoteStarts;
            lastStart = position;
        }
        else if (message.isAllNotesOff())
            heldNotes = 1; // the next step takes it to zero and releases
    }
    const double startPpqBefore = noteStartPpq;
    if (lastStart >= 0)
        noteStartPpq = ppqAtChunk + lastStart * ppqPerSample;

    std::fill(modCutoff.begin(), modCutoff.begin() + length, 0.0f);
    std::fill(modPitch.begin(), modPitch.begin() + length, 0.0f);
    std::fill(modOscMix.begin(), modOscMix.begin() + length, 0.0f);
    std::fill(modWidth.begin(), modWidth.begin() + length, 0.0f);
    std::fill(modVolume.begin(), modVolume.begin() + length, 1.0f);

    // Each modulator, every sample: its swing (what depth scales) and its raw -1..1 value.
    for (size_t m = 0; m < settings.modulators.size(); ++m)
    {
        const auto& modulator = settings.modulators[m];
        auto& swing = modSwing[m];
        auto& raw = modRaw[m];
        if (modulator.type == modulation::Type::lfo)
        {
            const auto& lfo = modulator.lfo;
            double anchor = startPpqBefore;
            int held = heldNotes;
            int next = 0;
            for (int i = 0; i < length; ++i)
            {
                const double ppq = ppqAtChunk + i * ppqPerSample;
                for (; next < numEvents && events[static_cast<size_t>(next)].position <= i; ++next)
                {
                    if (events[static_cast<size_t>(next)].on)
                    {
                        anchor = ppq;
                        if (lfo.retrigger && held == 0)
                            lfos[m].restart();
                        ++held;
                    }
                    else
                        held = juce::jmax(0, held - 1);
                }
                // Always advance the LFO so its smoothing stays continuous.
                const float value = lfos[m].valueAt(lfo.retrigger ? ppq - anchor : ppq, lfo.beats, lfo.shape,
                                                    lfo.phase, lfo.flow, m);
                raw[static_cast<size_t>(i)] = value;
                // Unipolar swings one way, from the knob up; bipolar both ways around it.
                swing[static_cast<size_t>(i)] = lfo.unipolar ? 0.5f + 0.5f * value : value;
            }
        }
        else if (modulator.type == modulation::Type::envelope)
        {
            auto& envelope = envelopes[m];
            envelope.setParameters(modulator.attackMs, modulator.decayMs, modulator.sustain,
                                   modulator.releaseMs);
            int next = 0, held = heldNotes;
            for (int i = 0; i < length; ++i)
            {
                for (; next < numEvents && events[static_cast<size_t>(next)].position <= i; ++next)
                {
                    if (events[static_cast<size_t>(next)].on)
                    {
                        ++held;
                        envelope.noteOn();
                    }
                    else if (held > 0 && --held == 0)
                        envelope.noteOff();
                }
                const float value = envelope.next();
                swing[static_cast<size_t>(i)] = value;
                raw[static_cast<size_t>(i)] = 2.0f * value - 1.0f;
            }
        }
        else if (modulator.type == modulation::Type::velocity)
        {
            // v1.6: the newest note's velocity (each voice uses its own on the per-sample targets).
            int next = 0;
            float velocity = lastVelocity;
            for (int i = 0; i < length; ++i)
            {
                for (; next < numEvents && events[static_cast<size_t>(next)].position <= i; ++next)
                    if (events[static_cast<size_t>(next)].on)
                        velocity = events[static_cast<size_t>(next)].velocity;
                swing[static_cast<size_t>(i)] = velocity;
                raw[static_cast<size_t>(i)] = 2.0f * velocity - 1.0f;
            }
        }
        else
        {
            std::fill(swing.begin(), swing.begin() + length, 0.0f);
            std::fill(raw.begin(), raw.begin() + length, 0.0f);
            envelopes[m].reset();
        }
        modulatorValue[m] = swing[static_cast<size_t>(length - 1)];
    }

    // Held notes, for the envelopes (counted once, whichever slots are envelopes), and the newest
    // velocity.
    for (int e = 0; e < numEvents; ++e)
        if (events[static_cast<size_t>(e)].on)
            lastVelocity = events[static_cast<size_t>(e)].velocity;
    for (int e = 0; e < numEvents; ++e)
        heldNotes = events[static_cast<size_t>(e)].on ? heldNotes + 1 : juce::jmax(0, heldNotes - 1);

    // The routes that act inside the voices, every sample (the five targets LFOs had before v1.1,
    // applied exactly as they were).
    const float knobPosition = choices::cutoffKnob::toNormal(settings.cutoffHz);
    for (size_t r = 0; r < settings.routes.size(); ++r)
    {
        const auto& route = settings.routes[r];
        if (!route.isActive())
        {
            routeKey[r] = -1;
            continue;
        }
        if (route.destination > modulation::destination::volume || playsPerNote(settings, route))
            continue; // a knob route, or one the voices play note by note (v1.6)
        const auto& swing = modSwing[static_cast<size_t>(route.source - 1)];
        const auto& raw = modRaw[static_cast<size_t>(route.source - 1)];
        const bool volume = route.destination == modulation::destination::volume;
        // What the route moves: an offset, or for Volume a gain that dips, never boosts.
        auto target = [&](size_t index) {
            return volume ? 1.0f - std::abs(route.depth) * (0.5f - 0.5f * raw[index])
                          : swing[index] * route.depth;
        };
        const int key = route.source * 1000 + route.destination;
        if (routeKey[r] != key)
        {
            routeKey[r] = key;
            routeState[r] = target(0);
        }
        const float a = smoothingCoefficient(route.smoothMs, 1);
        for (int i = 0; i < length; ++i)
        {
            const auto index = static_cast<size_t>(i);
            float& value = routeState[r];
            if (a >= 1.0f)
                value = target(index); // exactly as before rc.2 when not smoothed
            else
                value += a * (target(index) - value);
            switch (route.destination)
            {
            case modulation::destination::cutoff:
                // On the Cutoff knob's travel, Serum-style: 100% reaches the end of the knob.
                modCutoff[index] += choices::cutoffKnob::offset(
                    knobPosition, value, 1.0f, choices::cutoffKnob::sweepCeiling(settings.element));
                break;
            case modulation::destination::pitch:
                modPitch[index] += value * 2.0f; // up to +/- 2 semitones
                break;
            case modulation::destination::oscMix:
                modOscMix[index] += value;
                break;
            case modulation::destination::width:
                modWidth[index] += value;
                break;
            case modulation::destination::volume:
                modVolume[index] *= value;
                break;
            default:
                break;
            }
        }
    }
}

bool Engine::applyChunkModulation(int length, double ppqAtChunk, const EngineSettings& settings) noexcept
{
    // Acid's Evolve (v1.2): cutoff and filter decay drift with the song, held for each grid cell.
    if (newCell)
    {
        evolveCell[0] = factors::evolveOctaves(ppqAtChunk, settings.evolveCutoff, 0);
        evolveCell[1] = factors::evolveOctaves(ppqAtChunk, settings.evolveDecay, 1);
        sweepCell = factors::sweepAt(ppqAtChunk, settings.padSweepBars);
        if (settings.padVowelSweep > 0.0f)
            vowelCell = factors::sweepAt(ppqAtChunk - 0.5 * settings.padSweepBars, settings.padSweepBars);
    }
    bool evolved = false;
    if (settings.evolveCutoff > 0.0f || settings.evolveDecay > 0.0f)
    {
        chunkSettings = settings;
        chunkSettings.cutoffHz = juce::jlimit(20.0f, 20000.0f, settings.cutoffHz * std::exp2(evolveCell[0]));
        chunkSettings.filterDecayMs =
            juce::jlimit(5.0f, 10000.0f, settings.filterDecayMs * std::exp2(evolveCell[1]));
        evolved = true;
    }
    // Pad's Movement (v1.5.0-rc.2, Saar: the motion did not cover the range): a looping sweep on
    // the Cutoff knob's travel. At Movement 100 each cycle starts dark (about 300 Hz on the knob),
    // opens past where Tone set it to half way to about 16 kHz, and closes again; lower Movement
    // narrows the swing around Tone's setting.
    if (settings.padSweep > 0.0f)
    {
        if (!evolved)
            chunkSettings = settings;
        static const float floor = choices::cutoffKnob::toNormal(300.0f);
        static const float ceiling = choices::cutoffKnob::toNormal(16000.0f);
        const float knob = choices::cutoffKnob::toNormal(settings.cutoffHz);
        const float low = knob - settings.padSweep * juce::jmax(0.0f, knob - floor);
        const float high = knob + settings.padSweep * 0.5f * juce::jmax(0.0f, ceiling - knob);
        chunkSettings.cutoffHz = choices::cutoffKnob::fromNormal(low + sweepCell * (high - low));
        evolved = true;
    }
    if (settings.padVowelSweep > 0.0f)
    {
        if (!evolved)
            chunkSettings = settings;
        // Let the choir open a little behind the strings. The two links are
        // independent, so a manual Vowel or Cutoff stays where the player put it.
        const float swing = 2.0f * vowelCell - 1.0f;
        const float base = settings.vowelPosition;
        const float travel = juce::jmin(0.24f, swing < 0.0f ? base : 1.0f - base);
        chunkSettings.vowelPosition = base + settings.padVowelSweep * swing * travel;
        evolved = true;
    }
    // The knob routes: the modulator's value at the start of the grid cell, as a share of the
    // knob's own travel, added to where the knob stands (after the Factors), then clamped. A cell
    // the host's block boundary cut in two keeps the value its first part took.
    juce::ignoreUnused(length);
    bool copied = evolved;
    for (size_t r = 0; r < settings.routes.size(); ++r)
    {
        const auto& route = settings.routes[r];
        if (!route.isActive() ||
            modulation::destinationAt(route.destination).speed != modulation::Speed::perChunk)
            continue;
        if (!copied)
        {
            chunkSettings = settings;
            copied = true;
        }
        const auto& range = destinationRanges[static_cast<size_t>(route.destination)];
        float* field = fieldFor(chunkSettings, route.destination);
        if (field == nullptr || range.end <= range.start)
            continue;
        const float base = range.convertTo0to1(juce::jlimit(range.start, range.end, *field));
        if (newCell)
        {
            // Once per grid cell, so smoothing is the same in real time and in an export.
            const float target = modSwing[static_cast<size_t>(route.source - 1)][0] * route.depth;
            const int key = route.source * 1000 + route.destination;
            if (routeKey[r] != key)
            {
                routeKey[r] = key;
                routeState[r] = target;
            }
            routeState[r] += smoothingCoefficient(route.smoothMs, cellSize) * (target - routeState[r]);
        }
        const float moved = base + routeState[r];
        *field = range.convertFrom0to1(juce::jlimit(0.0f, 1.0f, moved));
    }
    return copied;
}

float* Engine::fieldFor(EngineSettings& s, int destination) noexcept
{
    switch (destination)
    {
    case 6:
        return &s.resonance;
    case 7:
        return &s.envAmount;
    case 8:
        return &s.filterDrive;
    case 9:
        return &s.keyTrack;
    case 10:
        return &s.accent;
    case 11:
        return &s.filterAttackMs;
    case 12:
        return &s.filterDecayMs;
    case 13:
        return &s.filterSustain;
    case 14:
        return &s.filterReleaseMs;
    case 15:
        return &s.filterCurve;
    case 16:
        return &s.ampAttackMs;
    case 17:
        return &s.ampDecayMs;
    case 18:
        return &s.ampSustain;
    case 19:
        return &s.ampReleaseMs;
    case 20:
        return &s.osc1.level;
    case 21:
        return &s.osc1.fineCents;
    case 22:
        return &s.osc1.detuneCents;
    case 23:
        return &s.osc1.width;
    case 24:
        return &s.osc2.level;
    case 25:
        return &s.osc2.fineCents;
    case 26:
        return &s.osc2.detuneCents;
    case 27:
        return &s.osc2.width;
    case 28:
        return &s.subLevel;
    case 29:
        return &s.noiseLevel;
    case 30:
        return &s.noiseHighPassHz;
    case 31:
        return &s.modAmount;
    case 32:
        return &s.glideMs;
    case 33:
        return &s.driveAmount;
    case 34:
        return &s.chorusRateHz;
    case 35:
        return &s.chorusDepth;
    case 36:
        return &s.chorusMix;
    case 37:
        return &s.delayFeedback;
    case 38:
        return &s.delayMix;
    case 39:
        return &s.reverbSize;
    case 40:
        return &s.reverbDamping;
    case 41:
        return &s.reverbMix;
    case 42:
        return &s.eqLowDb;
    case 43:
        return &s.eqMidDb;
    case 44:
        return &s.eqHighDb;
    case 45:
        return &s.mobileAmount;
    case 46:
        return &s.duckAmount;
    case 47:
        return &s.gate.depth;
    case 48:
        return &s.gate.mix;
    case 49:
        return &s.osc1.phaseRandom;
    case 50:
        return &s.osc2.phaseRandom;
    case 51:
        return &s.play.length; // v1.6: read by the SEQ/ARP at each step, not moved here
    default:
        return nullptr;
    }
}

void Engine::applyEffects(int length, double bpm, const EngineSettings& settings) noexcept
{
    float* l = left.data();
    float* r = right.data();

    // A first note at sample zero should have the same attack as one after silent pre-roll.
    // Use the actual first cell, including its modulation. Later changes keep their ramps.
    if (firstChunk)
    {
        drive.prime(settings.driveAmount, settings.driveBoost);
        distortion.prime(settings.distDrive, settings.distTone, settings.distMix);
        mobile.prime(settings.mobileAmount);
        isolator.prime(settings.eqLowDb, settings.eqMidDb, settings.eqHighDb);
        vowel.prime(settings.vowelMix);
        lastDelayMix = settings.delayMix;
        lastReverbMix = settings.reverbMix;
        firstChunk = false;
    }

    const bool acid = settings.element == choices::Element::acid;
    lowCut.process(l, r, length, settings.lowCutHz); // v1.5: off (0 Hz) unless set
    // rc.7: below the FX split the lows go around the effects, clean, and join again before the EQ.
    const bool split = settings.fxSplitHz >= 1.0f;
    if (split)
    {
        fxSplit.split(l, r, fxLowLeft.data(), fxLowRight.data(), length, settings.fxSplitHz);
        std::copy(l, l + length, fxTopLeft.begin());
        std::copy(r, r + length, fxTopRight.begin());
    }
    drive.process(l, r, length, settings.driveType, settings.driveAmount, settings.driveBoost, acid);
    distortion.process(l, r, length, settings.distType, settings.distDrive, settings.distTone,
                       settings.distMix);
    if (acid || settings.element == choices::Element::lead) // v1.4.0-rc.2: Lead's accents too
        for (int i = 0; i < length; ++i)
        {
            // About 2 ms, so a slide into an accent swells instead of clicking.
            const auto k = static_cast<size_t>(i);
            const float target = accentWeight[k] > 1.0e-7f ? accentGain[k] / accentWeight[k] : 1.0f;
            accentSmoothed += (target - accentSmoothed) * accentCoefficient;
            l[i] *= accentSmoothed;
            r[i] *= accentSmoothed;
            if (split) // the accent is the note's level: the lows (and the dry top) follow it too
            {
                fxLowLeft[k] *= accentSmoothed;
                fxLowRight[k] *= accentSmoothed;
                fxTopLeft[k] *= accentSmoothed;
                fxTopRight[k] *= accentSmoothed;
            }
        }
    mobile.process(l, r, length, settings.mobileAmount);
    vowel.process(l, r, length, settings.vowelPosition, settings.vowelMix); // v1.5: Mix 0 = off

    chorus.process(l, r, length, settings.chorusRateHz, settings.chorusDepth, settings.chorusMix,
                   settings.chorusMode);

    std::copy(l, l + length, dryLeft.begin());
    std::copy(r, r + length, dryRight.begin());
    ducker.analyse(dryLeft.data(), dryRight.data(), length, settings.spaceDuck);
    reverb.setShimmer(settings.reverbShimmer);
    const double delaySeconds = settings.delayBeats * 60.0 / juce::jmax(20.0, bpm);
    applySpaceBlend(length, delaySeconds, settings);
    if (split)
    {
        // (the accent is a level, not an effect: it stays on the dry top too)
        fxSplit.keepAboveSplit(l, r, fxTopLeft.data(), fxTopRight.data(), length);
        for (int i = 0; i < length; ++i)
        {
            l[i] += fxLowLeft[static_cast<size_t>(i)];
            r[i] += fxLowRight[static_cast<size_t>(i)];
        }
    }
    if (settings.eqMode == choices::EqMode::isolator)
        isolator.process(l, r, length, settings.eqLowDb, settings.eqMidDb, settings.eqHighDb);
    else
        equaliser.process(l, r, length, settings.eqLowDb, settings.eqMidDb, settings.eqHighDb);
    lowMono.process(l, r, length, settings.lowMonoHz);
    // The nonlinear filter and the asymmetric drive can each leave a DC offset.
    // Remove it after the bands rejoin, before the dry kick. At 50 Hz this costs
    // about 0.04 dB. The kick transient and its separate output stay untouched.
    for (int i = 0; i < length; ++i)
    {
        l[i] -= biasLeft.process(l[i]);
        r[i] -= biasRight.process(r[i]);
    }
}

// Blend (v1.3.2, Saar: our 100% wet sounded like 50% elsewhere; measured: at 100% the effect sat
// 6 to 9 dB under a dry signal that never left). As in most synths: delay, then reverb on the
// delayed sound, each a dry/wet crossfade (equal power, so 50% is not a dip), 100% = all effect.
// Ducking still dips the effect while the dry plays. Mix moves glide at a fixed rate (10 ms end to
// end; v1.6, before: across the chunk, so the glide depended on the host's block size).
void Engine::applySpaceBlend(int length, double delaySeconds, const EngineSettings& settings) noexcept
{
    float* l = left.data();
    float* r = right.data();
    const auto slew = static_cast<float>(1.0 / (0.01 * sampleRate));
    const auto blend = [&](float& now, float to)
    {
        for (int i = 0; i < length; ++i)
        {
            now += juce::jlimit(-slew, slew, to - now);
            const float angle = now * juce::MathConstants<float>::halfPi;
            const auto k = static_cast<size_t>(i);
            l[i] = dryLeft[k] * std::cos(angle) + wetLeft[k] * std::sin(angle);
            r[i] = dryRight[k] * std::cos(angle) + wetRight[k] * std::sin(angle);
        }
    };

    // Once fully dry, discard the inaudible tail. Freezing a delay line here would play
    // part of the previous phrase when Mix comes back up. Keep processing through the fade.
    const float delayTarget = settings.delayMix > 0.0005f ? settings.delayMix : 0.0f;
    if (delayTarget > 0.0f || lastDelayMix > 0.0f)
    {
        std::fill(wetLeft.begin(), wetLeft.begin() + length, 0.0f);
        std::fill(wetRight.begin(), wetRight.begin() + length, 0.0f);
        delay.process(dryLeft.data(), dryRight.data(), wetLeft.data(), wetRight.data(), length, delaySeconds,
                      settings.delayFeedback, 1.0f, settings.delayPingPong, ducker.data());
        blend(lastDelayMix, delayTarget);
        if (lastDelayMix <= 0.0f)
            delay.reset();
        std::copy(l, l + length, dryLeft.begin()); // the reverb hears the echoes too
        std::copy(r, r + length, dryRight.begin());
    }

    const float reverbTarget = settings.reverbMix > 0.0005f ? settings.reverbMix : 0.0f;
    if (reverbTarget > 0.0f || lastReverbMix > 0.0f)
    {
        std::fill(wetLeft.begin(), wetLeft.begin() + length, 0.0f);
        std::fill(wetRight.begin(), wetRight.begin() + length, 0.0f);
        reverb.process(dryLeft.data(), dryRight.data(), wetLeft.data(), wetRight.data(), length,
                       settings.reverbSize, settings.reverbDamping, settings.reverbPreDelayMs, 1.0f,
                       ducker.data());
        blend(lastReverbMix, reverbTarget);
        if (lastReverbMix <= 0.0f)
            reverb.reset();
    }
}

double Engine::tailSeconds(const EngineSettings& settings) const noexcept
{
    double tail = settings.ampReleaseMs / 1000.0;
    double effects = 0.0;
    if (settings.delayMix > 0.0005f)
        // The tempo is not known here: assume a slow 80 BPM so the tail is never cut short.
        effects = EchoDelay::tailSeconds(settings.delayBeats * 60.0 / 80.0, settings.delayFeedback);
    if (settings.reverbMix > 0.0005f)
        effects = juce::jmax(effects, settings.reverbPreDelayMs / 1000.0 +
                                          choices::reverbSeconds(settings.reverbSize) *
                                              (1.0 + 0.5 * settings.reverbShimmer)); // v1.5: rises longer
    return tail + effects;
}

} // namespace elementary::dsp
