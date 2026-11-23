#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cstdint>
#include <vector>

// The Lab's window into the audio thread (Elementary Dev only).
//
// While the Lab is open, every output block is copied into a lock-free FIFO together
// with the positions of note starts and how long the block took to render. The
// message thread reads it at its own pace. Nothing here allocates or locks after
// construction; when the Lab is closed the tap does nothing.

namespace elementary::lab
{

class LabTap
{
public:
    static constexpr int capacity = 1 << 17; // ~2.7 s of stereo at 48 kHz
    static constexpr int markerCapacity = 512;

    LabTap()
        : left(static_cast<size_t>(capacity))
        , right(static_cast<size_t>(capacity))
        , markers(static_cast<size_t>(markerCapacity))
    {
    }

    // Message thread: start or stop listening. The reader drains whatever is left when it
    // opens; the FIFO itself is never reset, so reader and writer never race.
    // Frames and note starts are numbered from the tap's creation (see readPosition()).
    void setOpen(bool shouldBeOpen) noexcept { open.store(shouldBeOpen); }
    bool isOpen() const noexcept { return open.load(); }

    // Audio thread, after rendering a block.
    void push(const juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& played, double sampleRate,
              double renderSeconds) noexcept
    {
        const int num = buffer.getNumSamples();
        if (num > 0)
        {
            const double load = renderSeconds / (num / sampleRate);
            cpuLoad.store(static_cast<float>(load));
            float peak = cpuPeak.load();
            if (load > peak)
                cpuPeak.store(static_cast<float>(load));
        }
        if (!open.load() || num == 0)
            return;

        // Whole blocks only: a block that does not fit is dropped with its note starts,
        // so the sample count and the markers always line up.
        if (samples.getFreeSpace() < num)
        {
            dropped.fetch_add(1);
            return;
        }
        const auto start = framesWritten.load();
        const float* l = buffer.getReadPointer(0);
        const float* r = buffer.getReadPointer(buffer.getNumChannels() > 1 ? 1 : 0);
        const auto scope = samples.write(num);
        copy(scope.startIndex1, scope.blockSize1, l, r, 0);
        copy(scope.startIndex2, scope.blockSize2, l, r, scope.blockSize1);

        for (const auto metadata : played)
            if (metadata.getMessage().isNoteOn() && markerFifo.getFreeSpace() > 0)
            {
                const auto slot = markerFifo.write(1);
                markers[static_cast<size_t>(slot.blockSize1 > 0 ? slot.startIndex1 : slot.startIndex2)] =
                    start + juce::jlimit(0, num - 1, metadata.samplePosition);
            }
        framesWritten.store(start + num);
    }

    // Message thread: takes everything written so far. Returns the frames read.
    template <typename SampleSink, typename MarkerSink>
    int pull(SampleSink&& onSamples, MarkerSink&& onMarker)
    {
        const auto markerScope = markerFifo.read(markerFifo.getNumReady());
        for (int i = 0; i < markerScope.blockSize1; ++i)
            onMarker(markers[static_cast<size_t>(markerScope.startIndex1 + i)]);
        for (int i = 0; i < markerScope.blockSize2; ++i)
            onMarker(markers[static_cast<size_t>(markerScope.startIndex2 + i)]);

        const int ready = samples.getNumReady();
        const auto scope = samples.read(ready);
        framesRead += ready;
        if (scope.blockSize1 > 0)
            onSamples(left.data() + scope.startIndex1, right.data() + scope.startIndex1, scope.blockSize1);
        if (scope.blockSize2 > 0)
            onSamples(left.data() + scope.startIndex2, right.data() + scope.startIndex2, scope.blockSize2);
        return ready;
    }

    // Message thread: the absolute number of the next frame pull() will hand over. Note starts
    // use the same numbering, so a reader that starts late (a reopened window) still lines up.
    std::int64_t readPosition() const noexcept { return framesRead; }

    float cpu() const noexcept { return cpuLoad.load(); }
    float takeCpuPeak() noexcept { return cpuPeak.exchange(0.0f); }
    int droppedBlocks() const noexcept { return dropped.load(); }

private:
    void copy(int index, int count, const float* l, const float* r, int offset) noexcept
    {
        for (int i = 0; i < count; ++i)
        {
            left[static_cast<size_t>(index + i)] = l[offset + i];
            right[static_cast<size_t>(index + i)] = r[offset + i];
        }
    }

    std::vector<float> left, right;
    std::vector<std::int64_t> markers;
    juce::AbstractFifo samples{capacity};
    juce::AbstractFifo markerFifo{markerCapacity};
    std::atomic<bool> open{false};
    std::atomic<std::int64_t> framesWritten{0};
    std::int64_t framesRead = 0; // reader side only
    std::atomic<float> cpuLoad{0.0f}, cpuPeak{0.0f};
    std::atomic<int> dropped{0};
};

} // namespace elementary::lab
