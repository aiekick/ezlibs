#pragma once

/*
MIT License

Copyright (c) 2014-2026 Stephane Cuillerdier (aka aiekick)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// The writing side of a track : one thread at a time writes, the thread that collects
// alone reads, no lock between them. A zone is two events, its begin and its end.

#include "track.hpp"

#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ez {
namespace profiler {

typedef uint64_t (*ClockFunction)();  // nanoseconds, never going back

struct Settings {
    uint32_t averageFrames{60};        // how many calls of a zone make its average
    ClockFunction pClock{nullptr};     // null : the steady clock
    uint32_t eventsPerThread{16384};   // what a track can take between two collects, two per zone, rounded up to a power of two
    uint32_t gpuClockPeriod{1000};     // in milliseconds : how often the clock of a gpu is matched again with the one of the cpu
    uint32_t gpuTimers{16384};         // the times a gpu track can wait for, two per zone, rounded up to a power of two
    uint32_t maxEndedTracks{32};       // the tracks kept once their thread is over
    uint32_t maxFrames{300};           // the past kept
    uint32_t maxGpuDelay{10};          // in frames : a frame is not waited for past it
    uint32_t maxGpuWait{1000};         // in milliseconds : a time that is waited for and still not there is lost, its commands were never sent
    uint32_t maxNameLength{256};       // a longer name is cut
    uint32_t maxNamesPerThread{4096};  // the different names of a thread, the others share one
    uint32_t maxZonesPerTrack{65536};  // the past kept of a track, whatever the frames say
};

enum EventKind { EventKind_Begin = 0, EventKind_BeginFrame, EventKind_End };

struct Event {
    uint64_t time{};
    uint64_t frame{};
    const Label* pLabel{nullptr};
    const void* pKey{nullptr};
    EventKind kind{EventKind_Begin};
};

class TrackRecorder {
public:
    static size_t roundUp(uint32_t aCount) {  // to a power of two
        size_t capacity = 1U;
        while (capacity < aCount) {
            capacity *= 2U;
        }
        return capacity;
    }

private:
    // One end of the ring, alone on its cache line : the two threads do not slow each other.
    struct Cursor {
        std::atomic<uint64_t> count{0U};
        char padding[64U - sizeof(std::atomic<uint64_t>)];
    };

private:
    // --- fixed at the birth ---
    const uint64_t m_id;
    const TrackKind m_kind;
    const std::thread::id m_threadId;
    const ClockFunction m_pClock;
    const size_t m_maxNames;
    // --- the ring ---
    std::vector<Event> m_ring;
    Cursor m_head;  // written by the thread
    Cursor m_tail;  // written by the collect
    std::atomic<uint64_t> m_droppedZones{0U};
    std::atomic<uint64_t> m_waitingFrame{0U};
    std::atomic<uint32_t> m_users{0U};  // 0 = the thread is over
    std::atomic<bool> m_orphan{false};  // the profiler is gone
    // --- the thread only ---
    uint64_t m_openCount{};
    uint64_t m_droppedDepth{};  // the zones open under one there was no room for, itself included
    std::vector<char> m_text;
    std::deque<Label> m_labels;           // never moved : the events point at them
    std::vector<const Label*> m_buckets;  // open addressing, a power of two
    Label m_otherNames;
    // --- under the mutex ---
    mutable std::mutex m_nameMutex;
    std::string m_name;

public:
    TrackRecorder(uint64_t aId, TrackKind aKind, const std::string& aName, const Settings& aSettings, ClockFunction apClock)
        : m_id(aId), m_kind(aKind), m_threadId(std::this_thread::get_id()), m_pClock(apClock), m_maxNames(aSettings.maxNamesPerThread) {
        m_ring.resize(roundUp(aSettings.eventsPerThread));
        m_text.resize(static_cast<size_t>(aSettings.maxNameLength) + 1U);
        m_buckets.resize(64U, nullptr);
        m_otherNames.name = "(other names)";
        m_otherNames.hash = Hash::text(0U, m_otherNames.name.c_str());
        m_name = aName;
    }
    TrackRecorder(const TrackRecorder&) = delete;
    TrackRecorder& operator=(const TrackRecorder&) = delete;

    // --- the thread ---

    // False : no room, nothing is written, and the end must come by endDropped.
    bool begin(EventKind aKind, uint64_t aFrame, const void* apKey, const char* apSection, const char* apFormat, va_list aArgs) {
        // the ends of the zones already open always have their place : a tree never stays open for want of room
        const uint64_t used = m_head.count.load(std::memory_order_relaxed) - m_tail.count.load(std::memory_order_acquire);
        if ((m_droppedDepth > 0U) || ((used + m_openCount + 2U) > m_ring.size())) {
            ++m_droppedDepth;
            m_droppedZones.fetch_add(1U, std::memory_order_relaxed);
            return false;
        }
        Event event;
        event.frame = aFrame;
        event.kind = aKind;
        event.pKey = apKey;
        event.pLabel = getLabel(apSection, apFormat, aArgs);
        event.time = m_pClock();  // last : the zone does not pay for its own name
        ++m_openCount;
        m_push(event);
        return true;
    }
    void end() {
        Event event;
        event.time = m_pClock();
        event.kind = EventKind_End;
        --m_openCount;
        m_push(event);
    }
    void endDropped() {
        --m_droppedDepth;
    }
    // The events whose times are known later : the caller keeps their order, and never
    // writes an end without its begin. False : no room before the next collect.
    bool write(const Event& aEvent) {
        const uint64_t used = m_head.count.load(std::memory_order_relaxed) - m_tail.count.load(std::memory_order_acquire);
        if (used >= m_ring.size()) {
            return false;
        }
        m_push(aEvent);
        return true;
    }
    const Label* getLabel(const char* apSection, const char* apFormat, va_list aArgs) {
        return m_findLabel((apSection != nullptr) ? apSection : "", m_format(apFormat, aArgs));
    }
    void countDroppedZone() {
        m_droppedZones.fetch_add(1U, std::memory_order_relaxed);
    }
    // After the events it speaks of : who reads it before them never believes a frame over too early.
    void setWaitingFrame(uint64_t aFrame) {
        m_waitingFrame.store(aFrame, std::memory_order_release);
    }
    uint64_t now() const {
        return m_pClock();
    }
    bool hasOpenZone() const {
        return (m_openCount > 0U) || (m_droppedDepth > 0U);
    }
    void leave() {
        m_users.fetch_sub(1U, std::memory_order_release);
    }

    // --- any thread ---

    uint64_t getId() const {
        return m_id;
    }
    TrackKind getKind() const {
        return m_kind;
    }
    std::thread::id getThreadId() const {
        return m_threadId;
    }
    void join() {
        m_users.fetch_add(1U, std::memory_order_relaxed);
    }
    bool isAlive() const {
        return m_users.load(std::memory_order_acquire) > 0U;
    }
    void setOrphan() {
        m_orphan.store(true, std::memory_order_release);
    }
    bool isOrphan() const {
        return m_orphan.load(std::memory_order_acquire);
    }
    void setName(const std::string& aName) {
        std::lock_guard<std::mutex> lock(m_nameMutex);
        m_name = aName;
    }
    std::string getName() const {
        std::lock_guard<std::mutex> lock(m_nameMutex);
        return m_name;
    }

    // --- the collect ---

    uint64_t getWaitingFrame() const {
        return m_waitingFrame.load(std::memory_order_acquire);
    }
    uint64_t getDroppedZones() const {
        return m_droppedZones.load(std::memory_order_relaxed);
    }
    // aFunction(event) for each event written since the last time, in their order.
    template <typename TFunction>
    void drain(TFunction aFunction) {
        const uint64_t head = m_head.count.load(std::memory_order_acquire);
        uint64_t tail = m_tail.count.load(std::memory_order_relaxed);
        for (; tail != head; ++tail) {
            aFunction(m_ring[static_cast<size_t>(tail) & (m_ring.size() - 1U)]);
        }
        m_tail.count.store(tail, std::memory_order_release);
    }
    // Once the thread is over and its events are read : the names stay, the ring goes.
    void freeRing() {
        std::vector<Event>().swap(m_ring);
    }

private:
    void m_push(const Event& aEvent) {
        const uint64_t head = m_head.count.load(std::memory_order_relaxed);
        m_ring[static_cast<size_t>(head) & (m_ring.size() - 1U)] = aEvent;
        m_head.count.store(head + 1U, std::memory_order_release);
    }

    const char* m_format(const char* apFormat, va_list aArgs) {
        if (apFormat == nullptr) {
            return "";
        }
        if (std::strchr(apFormat, '%') == nullptr) {  // nothing to format
            const size_t length = std::strlen(apFormat);
            if (length < m_text.size()) {
                return apFormat;
            }
            std::memcpy(m_text.data(), apFormat, m_text.size() - 1U);
            m_text.back() = '\0';
            m_dropCutCharacter();
            return m_text.data();
        }
        const int written = std::vsnprintf(m_text.data(), m_text.size(), apFormat, aArgs);
        if (written < 0) {
            return "";
        }
        if (static_cast<size_t>(written) >= m_text.size()) {
            m_dropCutCharacter();
        }
        return m_text.data();
    }

    // A name cut in the middle of an utf-8 character loses the piece that is left of it.
    void m_dropCutCharacter() {
        const size_t length = std::strlen(m_text.data());
        size_t start = length;
        while ((start > 0U) && ((static_cast<uint8_t>(m_text[start - 1U]) & 0xC0U) == 0x80U)) {
            --start;
        }
        if (start == 0U) {
            return;  // not utf-8
        }
        const uint8_t lead = static_cast<uint8_t>(m_text[start - 1U]);
        const size_t wanted = (lead >= 0xF0U) ? 4U : ((lead >= 0xE0U) ? 3U : ((lead >= 0xC0U) ? 2U : 1U));
        if ((length - start + 1U) < wanted) {
            m_text[start - 1U] = '\0';
        }
    }

    const Label* m_findLabel(const char* apSection, const char* apName) {
        const uint64_t hash = Hash::text(Hash::text(14695981039346656037ULL, apSection), apName);
        size_t bucket = static_cast<size_t>(hash) & (m_buckets.size() - 1U);
        while (m_buckets[bucket] != nullptr) {
            const Label& label = *m_buckets[bucket];
            if ((label.hash == hash) && (label.name == apName) && (label.section == apSection)) {
                return &label;
            }
            bucket = (bucket + 1U) & (m_buckets.size() - 1U);
        }
        if (m_labels.size() >= m_maxNames) {
            return &m_otherNames;
        }
        m_labels.emplace_back();
        Label& label = m_labels.back();
        label.section = apSection;
        label.name = apName;
        label.hash = hash;
        m_buckets[bucket] = &label;
        if ((m_labels.size() * 2U) > m_buckets.size()) {
            m_growBuckets();
        }
        return &label;
    }

    void m_growBuckets() {
        m_buckets.assign(m_buckets.size() * 2U, nullptr);
        for (const auto& label : m_labels) {
            size_t bucket = static_cast<size_t>(label.hash) & (m_buckets.size() - 1U);
            while (m_buckets[bucket] != nullptr) {
                bucket = (bucket + 1U) & (m_buckets.size() - 1U);
            }
            m_buckets[bucket] = &label;
        }
    }
};

}  // namespace profiler
}  // namespace ez
