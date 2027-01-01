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

// ezProfiler, amalgamated : ONE header, everything ezProfiler needs. Generated from
// include/ezlibs/ezProfiler/ by single_include/amalgamate_ezprofiler.cmake - never
// edit it by hand, edit the sources and run the script again.
// ---- begin ezProfiler/all.hpp ----


// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// The cpu, the gpu, and every api of it : none of them asks for a header of the api.

// ---- begin ezProfiler/opengl.hpp ----


// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// The zones of an opengl context (gpu.hpp says how to write them). It needs OpenGL 3.3,
// or GL_ARB_timer_query. No header of opengl is asked for : the functions come from the
// loader of the app, glfwGetProcAddress or any other.
//
//   // the context current, on its thread
//   std::string error;
//   auto pTrack = ez::profiler::GlTrack::create("gpu", glfwGetProcAddress, ez::profiler::Profiler::ref(), &error);
//   ...
//   pTrack.reset();  // before its context goes, while it is current
//
// The timers of a context are not seen by the ones it shares with : each context has
// its own track, made and read on its own thread.

// ---- begin ezProfiler/gpu.hpp ----


// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// The zones of the gpu, whatever the api. A track is a place where commands run in
// order : a context, a queue. Its zones are written with the commands, their times
// are read a few frames later without waiting for them, and join the frame that
// asked for them. Who reads finds the same Track, Tree and Zone as for a thread.
//
//   auto pGpu = ez::profiler::GlTrack::create("gpu", glfwGetProcAddress);  // opengl.hpp
//   void loop() {
//       EZ_PROFILER_FRAME("app", "Frame");
//       {
//           EZ_PROFILER_GPU_SCOPE("render", "node %s", name);
//           ...  // the commands of this block
//       }
//       EZ_PROFILER_GPU_RESOLVE();                     // once per frame, on each context
//       ez::profiler::Profiler::ref().collect();
//   }
//
// Several contexts, shared or not : one track each. A track is used by the thread its
// context is current on, setCurrent says it after each change of context.

// ---- begin ezProfiler/ezProfiler.hpp ----


// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// ezProfiler : where the time goes, zone by zone, on every thread of an app. It
// measures and gives plain data (track.hpp) ; it draws nothing.
//
//   void loop() {
//       EZ_PROFILER_FRAME("app", "Frame");                 // one per turn of the main loop
//       {
//           EZ_PROFILER_SCOPE("render", "node %s", name);  // measured until the end of the block
//           ...
//       }
//   }
//   void worker() {
//       EZ_PROFILER_THREAD("bake");                        // the name of its track
//       EZ_PROFILER_SCOPE("bake", "glyphs");
//   }
//
//   auto& profiler = ez::profiler::Profiler::ref();
//   profiler.setActive(panelIsVisible);                    // off by default
//   profiler.collect();                                    // once per frame, then read
//   for (const auto& track : profiler.getTracks()) { ... }
//
// While nothing records, a zone costs one test : neither its name nor its arguments
// are looked at. EZ_PROFILER_STRIP defined, the macros are empty.

// ---- begin ezProfiler/recorder.hpp ----


// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// The writing side of a track : one thread at a time writes, the thread that collects
// alone reads, no lock between them. A zone is two events, its begin and its end.

// ---- begin ezProfiler/track.hpp ----


// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// What the profiler gives to read : plain data, that says nothing of who measured
// it nor of who draws it.
//
//   Track : one line of time (a thread, a context of the gpu), its past in trees
//   Tree  : a zone opened with none around it, and all that ran inside
//   Zone  : one call, from its begin to its end
//   Frame : one turn of the main loop, its number is written on the trees
//
// Every time is in nanoseconds, on one clock for all the tracks.

// Raised when what is given here, or how it is measured, changes in a way its readers
// must follow : they say the one they were written for.
#ifdef EZ_PROFILER_VERSION
#error "ezProfiler comes twice in this file, from two places : keep one of them (ezlibs, or the copy a library carries)"
#endif
#define EZ_PROFILER_VERSION 2

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace ez {
namespace profiler {

class Hash {
public:
    static uint64_t text(uint64_t aSeed, const char* apText) {
        uint64_t hash = aSeed;
        for (const char* pChar = apText; *pChar != '\0'; ++pChar) {
            hash = (hash ^ static_cast<uint8_t>(*pChar)) * 1099511628211ULL;
        }
        return (hash ^ 0xFFU) * 1099511628211ULL;  // the end of the text counts : "ab","c" is not "a","bc"
    }
    static uint64_t combine(uint64_t aFirst, uint64_t aSecond) {
        uint64_t hash = aFirst ^ (aSecond + 0x9E3779B97F4A7C15ULL + (aFirst << 6U) + (aFirst >> 2U));
        hash = (hash ^ (hash >> 30U)) * 0xBF58476D1CE4E5B9ULL;
        hash = (hash ^ (hash >> 27U)) * 0x94D049BB133111EBULL;
        return hash ^ (hash >> 31U);
    }
};

// The two texts of a zone, kept once however many times it runs.
struct Label {
    std::string section;
    std::string name;
    uint64_t hash{};
};

struct Zone {
    uint64_t begin{};
    uint64_t end{};
    // the same zone keeps its id from one frame to the next : its label, its key, its
    // parents, and its rank when a parent calls it several times
    uint64_t id{};
    const Label* pLabel{nullptr};  // alive as long as a copy of its track
    uint32_t depth{};
    uint32_t parent{};  // its index in the tree, the root is its own parent
    uint32_t next{};    // the index after its last descendant, 0 while it runs

    bool isRunning() const {
        return next == 0U;
    }
    uint64_t getDuration() const {
        return isRunning() ? 0U : (end - begin);
    }
};

struct Tree {
    std::vector<Zone> zones;  // a parent before its children, in the order of the calls : [0] is the root
    uint64_t frame{};         // the frame it began in, 0 = none
};

struct Frame {
    uint64_t begin{};
    uint64_t end{};
    uint64_t number{};   // from 1
    uint64_t trackId{};  // the thread that runs the frames
};

// A zone over its last frames.
struct Average {
    uint64_t offset{};  // from the begin of its root
    uint64_t duration{};
    uint64_t minDuration{};
    uint64_t maxDuration{};
    uint32_t count{};  // how many calls it is made of
};

// The last calls of one zone.
class AverageWindow {
private:
    struct Sample {
        uint64_t offset;
        uint64_t duration;
    };
    std::vector<Sample> m_samples;
    size_t m_next{};
    uint64_t m_offsetSum{};
    uint64_t m_durationSum{};
    uint64_t m_lastTree{};

public:
    void add(uint64_t aOffset, uint64_t aDuration, size_t aMaxCount, uint64_t aTree) {
        const Sample sample = {aOffset, aDuration};
        if (m_samples.size() < aMaxCount) {
            m_samples.push_back(sample);
        } else {
            m_offsetSum -= m_samples[m_next].offset;
            m_durationSum -= m_samples[m_next].duration;
            m_samples[m_next] = sample;
            m_next = (m_next + 1U) % m_samples.size();
        }
        m_offsetSum += aOffset;
        m_durationSum += aDuration;
        m_lastTree = aTree;
    }
    uint64_t getLastTree() const {
        return m_lastTree;
    }
    Average get() const {
        Average average;
        if (m_samples.empty()) {
            return average;
        }
        average.count = static_cast<uint32_t>(m_samples.size());
        average.offset = m_offsetSum / m_samples.size();
        average.duration = m_durationSum / m_samples.size();
        average.minDuration = m_samples[0].duration;
        for (const auto& sample : m_samples) {
            average.minDuration = (sample.duration < average.minDuration) ? sample.duration : average.minDuration;
            average.maxDuration = (sample.duration > average.maxDuration) ? sample.duration : average.maxDuration;
        }
        return average;
    }
};

enum TrackKind {
    TrackKind_Thread = 0,
    TrackKind_Gpu  // a context or a queue : its times come a few frames after the zones
};

struct Track {
    uint64_t id{};
    TrackKind kind{TrackKind_Thread};
    std::string name;
    bool alive{true};         // its thread still runs, its context still lives
    uint64_t waitingFrame{};  // the oldest frame whose times did not all come yet, 0 = none
    uint64_t droppedZones{};  // the zones there was no room for
    size_t zoneCount{};       // in the trees below
    std::deque<Tree> trees;   // the oldest first
    Tree running;             // what is open now, without a zone when nothing is
    std::unordered_map<uint64_t, AverageWindow> averages;  // by the id of the zone
    std::shared_ptr<const void> pLabels;                   // who owns the labels

    // False : this zone never came to its end.
    bool getAverage(uint64_t aZoneId, Average& aoAverage) const {
        const auto found = averages.find(aZoneId);
        if (found == averages.end()) {
            return false;
        }
        aoAverage = found->second.get();
        return true;
    }
    // What this track ran for a frame. The pointers hold until the next collect.
    std::vector<const Tree*> getTreesOfFrame(uint64_t aNumber) const {
        std::vector<const Tree*> found;
        for (const auto& tree : trees) {
            if (tree.frame == aNumber) {
                found.push_back(&tree);
            }
        }
        return found;
    }
};

}  // namespace profiler
}  // namespace ez
// ---- end ezProfiler/track.hpp ----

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
// ---- end ezProfiler/recorder.hpp ----
// track.hpp : inlined above

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#define EZ_PROFILER_PRINTF(aFormatIdx, aArgsIdx) __attribute__((format(printf, aFormatIdx, aArgsIdx)))
#else
#define EZ_PROFILER_PRINTF(aFormatIdx, aArgsIdx)
#endif

namespace ez {
namespace profiler {

class Profiler;

// The profiler the macros write to. A template, so that a header can own it.
template <typename TUnused>
struct CurrentProfiler {
    static std::atomic<Profiler*> pointer;
};
template <typename TUnused>
std::atomic<Profiler*> CurrentProfiler<TUnused>::pointer{nullptr};

class Profiler {
    friend class GpuTrack;
    friend class Scope;

private:
    enum FrameOpening {
        FrameOpening_Busy = 0,  // another frame is open
        FrameOpening_Done,
        FrameOpening_Stopped  // the recording ended since it was asked
    };
    // The recorders of the calling thread, one per profiler it wrote to.
    struct ThreadLink {
        uint64_t profilerUid;
        std::shared_ptr<TrackRecorder> pRecorder;
    };
    struct ThreadLinks {
        std::string name;  // given before the first zone, or while nothing records
        std::vector<ThreadLink> links;
        ~ThreadLinks() {
            for (auto& link : links) {
                link.pRecorder->leave();
            }
        }
    };
    // The state of a track between two collects.
    struct Builder {
        std::shared_ptr<TrackRecorder> pRecorder;
        std::vector<uint32_t> openZones;                      // their indices in the running tree
        std::unordered_map<uint64_t, uint32_t> childRanks;    // in the running tree
        std::unordered_map<uint64_t, uint32_t> rootRanks;     // in the frame of the last root
        uint64_t rootFrame{};
        uint64_t treeCount{};       // the trees ever ended
        uint64_t overflowDepth{};   // the zones open past the limit of a tree
        uint64_t overflowZones{};   // how many were lost that way
        size_t averagesLimit{64U};  // the forgotten zones are looked for past it
        bool runningIsFrame{};
    };

private:
    const uint64_t m_uid;
    // --- the switch and the frame, under m_stateMutex ---
    std::mutex m_stateMutex;
    std::atomic<bool> m_recording{false};
    std::atomic<uint64_t> m_currentFrame{0U};
    const TrackRecorder* m_pFrameOwner{nullptr};  // its thread has a frame open
    uint64_t m_lastFrame{};
    bool m_active{false};
    bool m_paused{false};
    // --- the threads, under m_recordersMutex ---
    mutable std::mutex m_recordersMutex;
    std::vector<std::shared_ptr<TrackRecorder>> m_newRecorders;  // not collected yet
    std::vector<std::shared_ptr<TrackRecorder>> m_recorders;
    uint64_t m_lastTrackId{};
    Settings m_settings;
    // --- the thread that collects ---
    std::vector<Builder> m_builders;  // one per track, same order
    std::vector<Track> m_tracks;
    std::deque<Frame> m_frames;
    uint64_t m_maxGpuDelay{};
    bool m_framesTrimmed{false};

public:
    // The one of the macros, made at the first call.
    static Profiler& ref() {
        auto& pointer = CurrentProfiler<void>::pointer;
        auto* pCurrent = pointer.load(std::memory_order_acquire);
        if (pCurrent != nullptr) {
            return *pCurrent;
        }
        // never destroyed : a thread may still close a zone while the program ends
        static Profiler* const spDefault = new Profiler();
        if (pointer.compare_exchange_strong(pCurrent, spDefault, std::memory_order_acq_rel)) {
            return *spDefault;
        }
        return *pCurrent;
    }
    // Another one for the macros : a plugin takes the one of its app, a dynamic
    // library has its own otherwise. null = back to the default one.
    static void setCurrent(Profiler* apProfiler) {
        CurrentProfiler<void>::pointer.store(apProfiler, std::memory_order_release);
    }
    // null while nothing records : the only test of a closed profiler.
    static Profiler* getRecording() {
        auto* pCurrent = CurrentProfiler<void>::pointer.load(std::memory_order_acquire);
        return ((pCurrent != nullptr) && pCurrent->isRecording()) ? pCurrent : nullptr;
    }
    // The name of the calling thread, for every profiler it writes to. It may come
    // at any time, recording or not.
    static void setThreadName(const std::string& aName) {
        auto& threadLinks = m_getThreadLinks();
        threadLinks.name = aName;
        for (auto& link : threadLinks.links) {
            link.pRecorder->setName(aName);
        }
    }

public:
    explicit Profiler(const Settings& aSettings = Settings()) : m_uid(m_makeUid()), m_settings(m_clamp(aSettings)) {
    }
    // No zone of it may be open.
    ~Profiler() {
        auto* pThis = this;
        CurrentProfiler<void>::pointer.compare_exchange_strong(pThis, nullptr);
        std::lock_guard<std::mutex> lock(m_recordersMutex);
        for (auto& pRecorder : m_recorders) {
            pRecorder->setOrphan();
        }
    }
    Profiler(const Profiler&) = delete;
    Profiler& operator=(const Profiler&) = delete;

    // --- any thread ---

    // Active : an app measures while someone looks, off by default. Paused : what was
    // measured stays to be read, nothing more comes. A frame that is open is measured
    // to its end first, so the last one is never cut.
    void setActive(bool aActive) {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_active = aActive;
        m_updateRecording();
    }
    void setPaused(bool aPaused) {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_paused = aPaused;
        m_updateRecording();
    }
    bool isActive() {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        return m_active;
    }
    bool isPaused() {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        return m_paused;
    }
    bool isRecording() const {
        return m_recording.load(std::memory_order_relaxed);
    }
    Settings getSettings() const {
        std::lock_guard<std::mutex> lock(m_recordersMutex);
        return m_settings;
    }

    // --- the thread that collects : always the same, or one at a time ---

    // The values out of bounds are brought back. The clock, the events and the names
    // are taken by the threads that come after, the rest holds from the next collect.
    void setSettings(const Settings& aSettings) {
        const auto settings = m_clamp(aSettings);
        std::lock_guard<std::mutex> lock(m_recordersMutex);
        if (settings.averageFrames != m_settings.averageFrames) {
            for (auto& track : m_tracks) {
                track.averages.clear();
            }
        }
        m_settings = settings;
    }
    // Reads what the threads wrote since the last call, and forgets what is too old.
    // A thread not collected in time loses zones, and says how many.
    void collect() {
        const auto settings = m_takeNewRecorders();
        for (size_t trackIdx = 0U; trackIdx < m_tracks.size(); ++trackIdx) {
            m_collectTrack(m_tracks[trackIdx], m_builders[trackIdx], settings);
        }
        m_forgetFrames(settings);
        m_forgetTracks(settings);
        m_maxGpuDelay = settings.maxGpuDelay;
    }
    // The past is dropped, the threads go on.
    void clear() {
        m_takeNewRecorders();
        for (size_t trackIdx = 0U; trackIdx < m_tracks.size(); ++trackIdx) {
            auto& track = m_tracks[trackIdx];
            auto& builder = m_builders[trackIdx];
            builder.pRecorder->drain([](const Event&) {});
            const auto pRecorder = builder.pRecorder;
            builder = Builder();
            builder.pRecorder = pRecorder;
            track.averages.clear();
            track.running = Tree();
            track.trees.clear();
            track.zoneCount = 0U;
        }
        m_frames.clear();
        m_framesTrimmed = false;
    }
    // They hold until the next collect. A copy of a track holds for good.
    const std::vector<Track>& getTracks() const {
        return m_tracks;
    }
    // The frames that are over, the oldest first.
    const std::deque<Frame>& getFrames() const {
        return m_frames;
    }
    // The last frame that is over with all its gpu times, the one to show ; 0 = none. A
    // context that stops reading its times does not hold it back past maxGpuDelay.
    uint64_t getLastCompleteFrame() const {
        if (m_frames.empty()) {
            return 0U;
        }
        const auto last = m_frames.back().number;
        auto limit = last;
        for (const auto& track : m_tracks) {
            if ((track.waitingFrame != 0U) && (track.waitingFrame <= limit)) {
                limit = track.waitingFrame - 1U;
            }
        }
        if ((last - limit) > m_maxGpuDelay) {
            limit = last - m_maxGpuDelay;
        }
        for (auto it = m_frames.rbegin(); it != m_frames.rend(); ++it) {
            if (it->number <= limit) {
                return it->number;
            }
        }
        return 0U;
    }

private:
    static uint64_t m_makeUid() {
        static std::atomic<uint64_t> s_lastUid{0U};
        return ++s_lastUid;
    }
    static uint64_t m_steadyClock() {
        return static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
    }
    static ThreadLinks& m_getThreadLinks() {
        static thread_local ThreadLinks s_threadLinks;
        return s_threadLinks;
    }
    static uint32_t m_clampValue(uint32_t aValue, uint32_t aMin, uint32_t aMax) {
        return (aValue < aMin) ? aMin : ((aValue > aMax) ? aMax : aValue);
    }
    static Settings m_clamp(const Settings& aSettings) {
        const uint32_t million = 1U << 20U;
        auto settings = aSettings;
        settings.averageFrames = m_clampValue(settings.averageFrames, 1U, million);
        settings.eventsPerThread = m_clampValue(settings.eventsPerThread, 16U, 64U * million);
        settings.gpuClockPeriod = m_clampValue(settings.gpuClockPeriod, 1U, 3600U * 1000U);
        settings.gpuTimers = m_clampValue(settings.gpuTimers, 4U, 64U * million);
        settings.maxFrames = m_clampValue(settings.maxFrames, 1U, million);
        settings.maxGpuWait = m_clampValue(settings.maxGpuWait, 1U, 3600U * 1000U);
        settings.maxNameLength = m_clampValue(settings.maxNameLength, 8U, million);
        settings.maxNamesPerThread = m_clampValue(settings.maxNamesPerThread, 1U, 64U * million);
        settings.maxZonesPerTrack = m_clampValue(settings.maxZonesPerTrack, 1U, 1024U * million);
        return settings;
    }

    // --- the threads that write ---

    TrackRecorder& m_getRecorder() {
        auto& threadLinks = m_getThreadLinks();
        for (auto& link : threadLinks.links) {
            if (link.profilerUid == m_uid) {
                return *link.pRecorder;
            }
        }
        return m_makeRecorder(threadLinks);
    }
    TrackRecorder& m_makeRecorder(ThreadLinks& aoThreadLinks) {
        auto& links = aoThreadLinks.links;
        for (size_t linkIdx = links.size(); linkIdx > 0U; --linkIdx) {
            const auto& recorder = *links[linkIdx - 1U].pRecorder;
            if (recorder.isOrphan() && !recorder.hasOpenZone()) {
                links.erase(links.begin() + static_cast<std::ptrdiff_t>(linkIdx - 1U));
            }
        }
        ThreadLink link;
        link.profilerUid = m_uid;
        {
            std::lock_guard<std::mutex> lock(m_recordersMutex);
            // a dynamic library has its own links : the thread may already have its track
            for (auto& pRecorder : m_recorders) {
                if ((pRecorder->getKind() == TrackKind_Thread) && pRecorder->isAlive() && (pRecorder->getThreadId() == std::this_thread::get_id())) {
                    link.pRecorder = pRecorder;
                }
            }
            if (link.pRecorder == nullptr) {
                link.pRecorder = m_addRecorder(TrackKind_Thread, "thread " + std::to_string(m_lastTrackId + 1U));
            }
            link.pRecorder->join();
        }
        if (!aoThreadLinks.name.empty()) {
            link.pRecorder->setName(aoThreadLinks.name);
        }
        links.push_back(link);
        return *links.back().pRecorder;
    }

    // Under m_recordersMutex.
    std::shared_ptr<TrackRecorder> m_addRecorder(TrackKind aKind, const std::string& aName) {
        const auto pClock = (m_settings.pClock != nullptr) ? m_settings.pClock : &Profiler::m_steadyClock;
        const auto pRecorder = std::make_shared<TrackRecorder>(++m_lastTrackId, aKind, aName, m_settings, pClock);
        m_recorders.push_back(pRecorder);
        m_newRecorders.push_back(pRecorder);
        return pRecorder;
    }
    std::shared_ptr<TrackRecorder> m_addGpuRecorder(const std::string& aName, Settings& aoSettings) {
        std::lock_guard<std::mutex> lock(m_recordersMutex);
        const auto pRecorder = m_addRecorder(TrackKind_Gpu, aName);
        pRecorder->join();
        aoSettings = m_settings;
        return pRecorder;
    }

    void m_updateRecording() {
        if (m_pFrameOwner != nullptr) {
            return;  // at the end of the frame
        }
        const auto recording = m_active && !m_paused;
        if (recording && !m_recording.load(std::memory_order_relaxed)) {
            m_currentFrame.store(0U, std::memory_order_relaxed);  // what comes before the next frame belongs to none
        }
        m_recording.store(recording, std::memory_order_relaxed);
    }
    FrameOpening m_openFrame(const TrackRecorder& aRecorder) {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        if (!m_recording.load(std::memory_order_relaxed)) {
            return FrameOpening_Stopped;
        }
        if (m_pFrameOwner != nullptr) {
            return FrameOpening_Busy;
        }
        m_pFrameOwner = &aRecorder;
        ++m_lastFrame;
        m_currentFrame.store(m_lastFrame, std::memory_order_relaxed);
        return FrameOpening_Done;
    }
    void m_closeFrame(bool aWritten) {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_pFrameOwner = nullptr;
        if (!aWritten) {
            m_currentFrame.store(0U, std::memory_order_relaxed);
        }
        m_updateRecording();
    }

    // --- the collect ---

    Settings m_takeNewRecorders() {
        std::vector<std::shared_ptr<TrackRecorder>> newRecorders;
        Settings settings;
        {
            std::lock_guard<std::mutex> lock(m_recordersMutex);
            newRecorders.swap(m_newRecorders);
            settings = m_settings;
        }
        for (auto& pRecorder : newRecorders) {
            Track track;
            track.id = pRecorder->getId();
            track.kind = pRecorder->getKind();
            track.pLabels = pRecorder;
            m_tracks.push_back(std::move(track));
            Builder builder;
            builder.pRecorder = pRecorder;
            m_builders.push_back(std::move(builder));
        }
        return settings;
    }

    void m_collectTrack(Track& aoTrack, Builder& aoBuilder, const Settings& aSettings) {
        if (!aoTrack.alive) {
            return;  // all was read
        }
        auto& recorder = *aoBuilder.pRecorder;
        const auto alive = recorder.isAlive();  // before the reading : once over, nothing more is written
        aoTrack.waitingFrame = alive ? recorder.getWaitingFrame() : 0U;  // before it too : what it no longer waits for is read below
        recorder.drain([&](const Event& aEvent) {
            if (aEvent.kind == EventKind_End) {
                m_endZone(aEvent, aoTrack, aoBuilder, aSettings);
            } else {
                m_beginZone(aEvent, aoTrack, aoBuilder, aSettings);
            }
        });
        aoTrack.name = recorder.getName();
        aoTrack.droppedZones = recorder.getDroppedZones() + aoBuilder.overflowZones;
        aoTrack.alive = alive;
        if (!alive) {
            aoTrack.running = Tree();
            recorder.freeRing();
        }
        while ((aoTrack.zoneCount > aSettings.maxZonesPerTrack) && (aoTrack.trees.size() > 1U)) {
            m_forgetOldestTree(aoTrack);
        }
        m_forgetAverages(aoTrack, aoBuilder);
    }

    void m_beginZone(const Event& aEvent, Track& aoTrack, Builder& aoBuilder, const Settings& aSettings) {
        auto& zones = aoTrack.running.zones;
        if ((aoBuilder.overflowDepth > 0U) || (zones.size() >= aSettings.maxZonesPerTrack)) {
            ++aoBuilder.overflowDepth;
            ++aoBuilder.overflowZones;
            return;
        }
        Zone zone;
        zone.begin = aEvent.time;
        zone.pLabel = aEvent.pLabel;
        const auto zoneIdx = static_cast<uint32_t>(zones.size());
        auto key = Hash::combine(aEvent.pLabel->hash, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(aEvent.pKey)));
        uint32_t rank = 0U;
        if (aoBuilder.openZones.empty()) {
            aoTrack.running.frame = aEvent.frame;
            aoBuilder.runningIsFrame = (aEvent.kind == EventKind_BeginFrame);
            aoBuilder.childRanks.clear();
            if (aoBuilder.rootFrame != aEvent.frame) {
                aoBuilder.rootFrame = aEvent.frame;
                aoBuilder.rootRanks.clear();
            }
            if (aEvent.frame != 0U) {  // without frames, the calls follow each other : all the same zone
                rank = aoBuilder.rootRanks[key]++;
            }
        } else {
            zone.parent = aoBuilder.openZones.back();
            zone.depth = zones[zone.parent].depth + 1U;
            key = Hash::combine(zones[zone.parent].id, key);
            rank = aoBuilder.childRanks[key]++;
        }
        zone.id = Hash::combine(key, rank);
        zones.push_back(zone);
        aoBuilder.openZones.push_back(zoneIdx);
    }

    void m_endZone(const Event& aEvent, Track& aoTrack, Builder& aoBuilder, const Settings& aSettings) {
        if (aoBuilder.overflowDepth > 0U) {
            --aoBuilder.overflowDepth;
            return;
        }
        if (aoBuilder.openZones.empty()) {
            return;  // its begin went with a clear
        }
        auto& zones = aoTrack.running.zones;
        auto& zone = zones[aoBuilder.openZones.back()];
        zone.end = aEvent.time;
        zone.next = static_cast<uint32_t>(zones.size());
        aoBuilder.openZones.pop_back();
        if (aoBuilder.openZones.empty()) {
            m_endTree(aoTrack, aoBuilder, aSettings);
        }
    }

    void m_endTree(Track& aoTrack, Builder& aoBuilder, const Settings& aSettings) {
        const auto& zones = aoTrack.running.zones;
        const auto& root = zones[0];
        ++aoBuilder.treeCount;
        for (const auto& zone : zones) {
            aoTrack.averages[zone.id].add(zone.begin - root.begin, zone.getDuration(), aSettings.averageFrames, aoBuilder.treeCount);
        }
        if (aoBuilder.runningIsFrame) {
            Frame frame;
            frame.begin = root.begin;
            frame.end = root.end;
            frame.number = aoTrack.running.frame;
            frame.trackId = aoTrack.id;
            // in their order, even when the frames went from one thread to another
            auto place = m_frames.end();
            while ((place != m_frames.begin()) && ((place - 1)->number > frame.number)) {
                --place;
            }
            m_frames.insert(place, frame);
        }
        aoTrack.zoneCount += zones.size();
        aoTrack.trees.push_back(std::move(aoTrack.running));
        aoTrack.running = Tree();
    }

    static void m_forgetOldestTree(Track& aoTrack) {
        aoTrack.zoneCount -= aoTrack.trees.front().zones.size();
        aoTrack.trees.pop_front();
    }

    // The zones that no tree shows any more leave the averages, looked for only when
    // their number doubled.
    static void m_forgetAverages(Track& aoTrack, Builder& aoBuilder) {
        if (aoTrack.averages.size() <= aoBuilder.averagesLimit) {
            return;
        }
        const auto oldestTree = aoBuilder.treeCount - aoTrack.trees.size();
        for (auto it = aoTrack.averages.begin(); it != aoTrack.averages.end();) {
            if (it->second.getLastTree() <= oldestTree) {
                it = aoTrack.averages.erase(it);
            } else {
                ++it;
            }
        }
        aoBuilder.averagesLimit = (aoTrack.averages.size() * 2U) + 64U;
    }

    void m_forgetFrames(const Settings& aSettings) {
        while (m_frames.size() > aSettings.maxFrames) {
            m_frames.pop_front();
            m_framesTrimmed = true;
        }
        if (!m_framesTrimmed) {
            return;
        }
        const auto oldestTime = m_frames.front().begin;
        for (auto& track : m_tracks) {
            while (!track.trees.empty() && (track.trees.front().zones[0].end < oldestTime)) {
                m_forgetOldestTree(track);
            }
        }
    }

    // A thread that is over leaves with the last of its past, or when too many did.
    void m_forgetTracks(const Settings& aSettings) {
        size_t endedCount = 0U;
        for (const auto& track : m_tracks) {
            endedCount += track.alive ? 0U : 1U;
        }
        for (size_t trackIdx = 0U; trackIdx < m_tracks.size();) {
            const auto& track = m_tracks[trackIdx];
            if (track.alive || (!track.trees.empty() && (endedCount <= aSettings.maxEndedTracks))) {
                ++trackIdx;
                continue;
            }
            --endedCount;
            {
                std::lock_guard<std::mutex> lock(m_recordersMutex);
                for (size_t recorderIdx = 0U; recorderIdx < m_recorders.size(); ++recorderIdx) {
                    if (m_recorders[recorderIdx] == m_builders[trackIdx].pRecorder) {
                        m_recorders.erase(m_recorders.begin() + static_cast<std::ptrdiff_t>(recorderIdx));
                        break;
                    }
                }
            }
            m_builders.erase(m_builders.begin() + static_cast<std::ptrdiff_t>(trackIdx));
            m_tracks.erase(m_tracks.begin() + static_cast<std::ptrdiff_t>(trackIdx));
        }
    }
};

// A zone, from its begin to the end of the block. The macros below use it.
class Scope {
private:
    enum State { State_None = 0, State_Dropped, State_Written };
    Profiler* m_pProfiler{nullptr};
    TrackRecorder* m_pRecorder{nullptr};
    State m_state{State_None};
    bool m_isFrame{false};

public:
    Scope() = default;
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    ~Scope() {
        if (m_state == State_Written) {
            m_pRecorder->end();
        } else if (m_state == State_Dropped) {
            m_pRecorder->endDropped();
        }
        if (m_isFrame) {
            m_pProfiler->m_closeFrame(m_state == State_Written);
        }
    }
    // apKey tells apart two zones of the same name under the same parent, null when
    // the name is enough. Once per scope. Nothing when the profiler records nothing.
    EZ_PROFILER_PRINTF(5, 6)
    void begin(Profiler& aProfiler, const void* apKey, const char* apSection, const char* apFormat, ...) {
        va_list args;
        va_start(args, apFormat);
        m_begin(aProfiler, EventKind_Begin, apKey, apSection, apFormat, args);
        va_end(args);
    }
    // A frame inside a frame, or on another thread meanwhile, is a plain zone.
    EZ_PROFILER_PRINTF(4, 5)
    void beginFrame(Profiler& aProfiler, const char* apSection, const char* apFormat, ...) {
        va_list args;
        va_start(args, apFormat);
        m_begin(aProfiler, EventKind_BeginFrame, nullptr, apSection, apFormat, args);
        va_end(args);
    }

private:
    void m_begin(Profiler& aProfiler, EventKind aKind, const void* apKey, const char* apSection, const char* apFormat, va_list aArgs) {
        if ((m_state != State_None) || !aProfiler.isRecording()) {
            return;
        }
        m_pProfiler = &aProfiler;
        m_pRecorder = &aProfiler.m_getRecorder();
        auto kind = aKind;
        if (kind == EventKind_BeginFrame) {
            // a frame is the root of its tree : with a zone around it, it is one more zone
            const auto opening = m_pRecorder->hasOpenZone() ? Profiler::FrameOpening_Busy : aProfiler.m_openFrame(*m_pRecorder);
            if (opening == Profiler::FrameOpening_Stopped) {
                return;  // nothing of it would be measured
            }
            m_isFrame = (opening == Profiler::FrameOpening_Done);
            kind = m_isFrame ? EventKind_BeginFrame : EventKind_Begin;
        }
        const auto frame = aProfiler.m_currentFrame.load(std::memory_order_relaxed);
        m_state = m_pRecorder->begin(kind, frame, apKey, apSection, apFormat, aArgs) ? State_Written : State_Dropped;
    }
};

}  // namespace profiler
}  // namespace ez

#define EZ_PROFILER_JOIN_NOW(aLeft, aRight) aLeft##aRight
#define EZ_PROFILER_JOIN(aLeft, aRight) EZ_PROFILER_JOIN_NOW(aLeft, aRight)

#ifndef EZ_PROFILER_STRIP

// (key, section, format, ...)
#define EZ_PROFILER_SCOPE_KEY(apKey, apSection, ...)                                    \
    ::ez::profiler::Scope EZ_PROFILER_JOIN(ezProfilerScope, __LINE__);                  \
    if (auto* EZ_PROFILER_JOIN(pEzProfiler, __LINE__) = ::ez::profiler::Profiler::getRecording()) \
    EZ_PROFILER_JOIN(ezProfilerScope, __LINE__).begin(*EZ_PROFILER_JOIN(pEzProfiler, __LINE__), apKey, apSection, __VA_ARGS__)
// (section, format, ...)
#define EZ_PROFILER_SCOPE(apSection, ...) EZ_PROFILER_SCOPE_KEY(nullptr, apSection, __VA_ARGS__)
// (section, format, ...)
#define EZ_PROFILER_FRAME(apSection, ...)                                               \
    ::ez::profiler::Scope EZ_PROFILER_JOIN(ezProfilerScope, __LINE__);                  \
    if (auto* EZ_PROFILER_JOIN(pEzProfiler, __LINE__) = ::ez::profiler::Profiler::getRecording()) \
    EZ_PROFILER_JOIN(ezProfilerScope, __LINE__).beginFrame(*EZ_PROFILER_JOIN(pEzProfiler, __LINE__), apSection, __VA_ARGS__)
#define EZ_PROFILER_THREAD(aName) ::ez::profiler::Profiler::setThreadName(aName)

#else

#define EZ_PROFILER_SCOPE_KEY(...) static_cast<void>(0)
#define EZ_PROFILER_SCOPE(...) static_cast<void>(0)
#define EZ_PROFILER_FRAME(...) static_cast<void>(0)
#define EZ_PROFILER_THREAD(aName) static_cast<void>(0)

#endif
// ---- end ezProfiler/ezProfiler.hpp ----

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ez {
namespace profiler {

// What is common to every api. The api itself gives the three functions below.
class GpuTrack {
private:
    // A begin or an end, whose time is in the timer of the same rank.
    struct PendingEvent {
        Event event;       // its time is the one of the cpu when it was written
        bool timed{true};  // false : its context was not current, there is no timer to read
    };

private:
    Profiler* m_pProfiler{nullptr};
    std::shared_ptr<TrackRecorder> m_pRecorder;
    // --- the zones written, whose times are not read yet ---
    std::vector<PendingEvent> m_pendings;  // a ring, a power of two
    uint64_t m_head{};
    uint64_t m_tail{};
    uint64_t m_openCount{};
    uint64_t m_droppedDepth{};  // the zones open under one there was no room for, itself included
    uint64_t m_rootFrame{};     // the frame of the tree being written
    uint64_t m_waitingFrame{};
    // --- the reading ---
    uint64_t m_readDepth{};     // the zones open in what was read
    uint64_t m_lastTime{};      // on the clock of the cpu
    uint64_t m_clockOffset{};   // cpu - gpu, it wraps as they do
    uint64_t m_clockTime{};     // when it was measured
    uint64_t m_clockPeriod{};
    uint64_t m_maxWait{};
    bool m_clockKnown{false};

public:
    // The track of the context that is current on the calling thread, null = none.
    // To say again each time another context becomes current. A dynamic library has
    // its own : it says it too.
    static void setCurrent(GpuTrack* apTrack) {
        m_getCurrentRef() = apTrack;
    }
    static GpuTrack* getCurrent() {
        return m_getCurrentRef();
    }
    // null while nothing records, or without a track : the only test of a closed profiler.
    static GpuTrack* getRecording() {
        auto* pCurrent = m_getCurrentRef();
        return ((pCurrent != nullptr) && pCurrent->isRecording()) ? pCurrent : nullptr;
    }

public:
    // No zone of it may be open, and no other thread may have it current.
    virtual ~GpuTrack() {
        if (m_getCurrentRef() == this) {
            m_getCurrentRef() = nullptr;
        }
        m_pRecorder->setWaitingFrame(0U);
        m_pRecorder->leave();
    }
    GpuTrack(const GpuTrack&) = delete;
    GpuTrack& operator=(const GpuTrack&) = delete;

    bool isRecording() const {
        return !m_pRecorder->isOrphan() && m_pProfiler->isRecording() && m_canWrite();
    }
    void setName(const std::string& aName) {
        m_pRecorder->setName(aName);
    }

    // --- the thread of the context, while this track is the current one ---

    // Reads the times that are there, waits for none. Once per frame, recording or not :
    // what was written before a pause comes after it.
    void resolve() {
        m_resolve(false);
    }
    // The same, and waits for all of them. For a context that goes to sleep, with nobody
    // to come back and read : a worker at the end of its job. A time that is not there
    // after Settings::maxGpuWait never comes : its commands were not sent.
    void finish() {
        m_resolve(true);
    }
    // False : no room, the end must come by endDropped.
    bool begin(const void* apKey, const char* apSection, const char* apFormat, va_list aArgs) {
        // the ends of the zones already open always have their place
        if ((m_droppedDepth > 0U) || (((m_head - m_tail) + m_openCount + 2U) > m_pendings.size())) {
            ++m_droppedDepth;
            m_pRecorder->countDroppedZone();
            return false;
        }
        Event event;
        event.kind = EventKind_Begin;
        event.pKey = apKey;
        event.pLabel = m_pRecorder->getLabel(apSection, apFormat, aArgs);
        if (m_openCount == 0U) {
            m_rootFrame = m_pProfiler->m_currentFrame.load(std::memory_order_relaxed);
        }
        ++m_openCount;
        m_write(event);
        return true;
    }
    void end() {
        Event event;
        event.kind = EventKind_End;
        --m_openCount;
        m_write(event);
    }
    void endDropped() {
        --m_droppedDepth;
    }

protected:
    GpuTrack(Profiler& aProfiler, const std::string& aName) : m_pProfiler(&aProfiler) {
        Settings settings;
        m_pRecorder = aProfiler.m_addGpuRecorder(aName, settings);
        m_pendings.resize(TrackRecorder::roundUp(settings.gpuTimers));
        m_clockPeriod = static_cast<uint64_t>(settings.gpuClockPeriod) * 1000000U;
        m_maxWait = static_cast<uint64_t>(settings.maxGpuWait) * 1000000U;
    }
    size_t m_getTimerCount() const {
        return m_pendings.size();
    }
    uint64_t m_readCpuClock() const {
        return m_pRecorder->now();
    }

    uint64_t m_getMaxWait() const {
        return m_maxWait;  // in nanoseconds
    }
    // The time of the gpu is read between two times of the cpu : the closest pair is kept,
    // a thread put aside in between would shift all the track. aReadGpuClock(uint64_t&)
    // says false when it has no time.
    template <typename TReadGpuClock>
    bool m_matchClocks(TReadGpuClock aReadGpuClock, uint64_t& aoCpuTime, uint64_t& aoGpuTime) const {
        const int32_t tryCount = 4;
        uint64_t bestGap = UINT64_MAX;
        for (int32_t tryIdx = 0; tryIdx < tryCount; ++tryIdx) {
            uint64_t gpuTime = 0U;
            const auto before = m_readCpuClock();
            const bool read = aReadGpuClock(gpuTime);
            const auto gap = m_readCpuClock() - before;
            if (read && (gap < bestGap)) {
                bestGap = gap;
                aoCpuTime = before + (gap / 2U);
                aoGpuTime = gpuTime;
            }
        }
        return bestGap != UINT64_MAX;
    }

    // False : there is nowhere to write a command now. No zone begins then, and one that
    // ends takes the last time known.
    virtual bool m_canWrite() const {
        return true;
    }
    // Asks for the time at which the commands written so far are done.
    virtual void m_writeTimer(size_t aTimerIdx) = 0;
    // In nanoseconds. False : it is not there yet, and when aWait it never comes.
    virtual bool m_readTimer(size_t aTimerIdx, bool aWait, uint64_t& aoTime) = 0;
    // The two clocks at the same moment. False : they can not be read now.
    virtual bool m_readClocks(uint64_t& aoCpuTime, uint64_t& aoGpuTime) = 0;

private:
    static GpuTrack*& m_getCurrentRef() {
        static thread_local GpuTrack* s_pCurrent = nullptr;
        return s_pCurrent;
    }

    void m_write(const Event& aEvent) {
        const auto pendingIdx = static_cast<size_t>(m_head) & (m_pendings.size() - 1U);
        auto& pending = m_pendings[pendingIdx];
        pending.event = aEvent;
        pending.event.frame = m_rootFrame;
        pending.event.time = m_pRecorder->now();
        pending.timed = (m_getCurrentRef() == this) && m_canWrite();
        if (pending.timed) {
            m_writeTimer(pendingIdx);
        }
        ++m_head;
        if ((m_waitingFrame == 0U) && (m_rootFrame != 0U)) {
            m_waitingFrame = m_rootFrame;
            m_pRecorder->setWaitingFrame(m_waitingFrame);
        }
    }

    void m_resolve(bool aWait) {
        if ((m_tail == m_head) || (m_getCurrentRef() != this)) {
            return;
        }
        const auto oldTail = m_tail;
        bool wait = aWait;
        for (; m_tail != m_head; ++m_tail) {
            const auto pendingIdx = static_cast<size_t>(m_tail) & (m_pendings.size() - 1U);
            const auto& pending = m_pendings[pendingIdx];
            uint64_t gpuTime = 0U;
            bool timed = pending.timed;
            if (timed && !m_readTimer(pendingIdx, wait, gpuTime)) {
                if (!aWait) {
                    break;
                }
                timed = false;  // lost, and the ones sent with it are not waited for again
                wait = false;
            }
            if (m_readDepth == 0U) {
                m_updateClock(false);  // between two trees only : a duration is never made of two offsets
            }
            auto event = pending.event;
            event.time = timed ? m_toCpuTime(gpuTime, pending.event.time) : m_lastTime;
            if (event.time < m_lastTime) {
                event.time = m_lastTime;
            }
            if (!m_pRecorder->write(event)) {
                break;  // the next collect makes room, nothing is lost meanwhile
            }
            m_lastTime = event.time;
            m_readDepth = (event.kind == EventKind_End) ? (m_readDepth - 1U) : (m_readDepth + 1U);
        }
        if (m_tail != oldTail) {
            m_updateWaitingFrame();
        }
    }

    // A tree that is still open is waited for, even when all its times so far are read.
    void m_updateWaitingFrame() {
        uint64_t waitingFrame = 0U;
        for (auto idx = m_tail; (idx != m_head) && (waitingFrame == 0U); ++idx) {
            waitingFrame = m_pendings[static_cast<size_t>(idx) & (m_pendings.size() - 1U)].event.frame;
        }
        if ((waitingFrame == 0U) && (m_openCount > 0U)) {
            waitingFrame = m_rootFrame;
        }
        m_waitingFrame = waitingFrame;
        m_pRecorder->setWaitingFrame(waitingFrame);
    }

    void m_updateClock(bool aForced) {
        const auto now = m_pRecorder->now();
        if (m_clockKnown && !aForced && ((now - m_clockTime) < m_clockPeriod)) {
            return;
        }
        uint64_t cpuTime = 0U;
        uint64_t gpuTime = 0U;
        if (m_readClocks(cpuTime, gpuTime)) {
            m_clockOffset = cpuTime - gpuTime;
            m_clockKnown = true;
        }
        m_clockTime = now;
    }

    // A time runs between the moment it was asked for and now. Far out of it, the clock
    // of the gpu started again from zero, or the driver gave anything.
    bool m_isPlausible(uint64_t aTime, uint64_t aWrittenTime) const {
        return ((aTime + m_clockPeriod) >= aWrittenTime) && (aTime <= (m_pRecorder->now() + m_clockPeriod));
    }
    uint64_t m_toCpuTime(uint64_t aGpuTime, uint64_t aWrittenTime) {
        auto time = aGpuTime + m_clockOffset;
        if (!m_isPlausible(time, aWrittenTime) && (m_readDepth == 0U)) {
            m_updateClock(true);
            time = aGpuTime + m_clockOffset;
        }
        return m_isPlausible(time, aWrittenTime) ? time : m_lastTime;
    }
};

// A zone of the gpu, from its begin to the end of the block. The macros below use it.
class GpuScope {
private:
    enum State { State_None = 0, State_Dropped, State_Written };
    GpuTrack* m_pTrack{nullptr};
    State m_state{State_None};

public:
    GpuScope() = default;
    GpuScope(const GpuScope&) = delete;
    GpuScope& operator=(const GpuScope&) = delete;
    ~GpuScope() {
        if (m_state == State_Written) {
            m_pTrack->end();
        } else if (m_state == State_Dropped) {
            m_pTrack->endDropped();
        }
    }
    // As Scope::begin. Once per scope.
    EZ_PROFILER_PRINTF(5, 6)
    void begin(GpuTrack& aTrack, const void* apKey, const char* apSection, const char* apFormat, ...) {
        if ((m_state != State_None) || !aTrack.isRecording()) {
            return;
        }
        m_pTrack = &aTrack;
        va_list args;
        va_start(args, apFormat);
        m_state = aTrack.begin(apKey, apSection, apFormat, args) ? State_Written : State_Dropped;
        va_end(args);
    }
};

}  // namespace profiler
}  // namespace ez

#ifndef EZ_PROFILER_STRIP

// (key, section, format, ...)
#define EZ_PROFILER_GPU_SCOPE_KEY(apKey, apSection, ...)                                \
    ::ez::profiler::GpuScope EZ_PROFILER_JOIN(ezProfilerGpuScope, __LINE__);            \
    if (auto* EZ_PROFILER_JOIN(pEzProfilerGpu, __LINE__) = ::ez::profiler::GpuTrack::getRecording()) \
    EZ_PROFILER_JOIN(ezProfilerGpuScope, __LINE__).begin(*EZ_PROFILER_JOIN(pEzProfilerGpu, __LINE__), apKey, apSection, __VA_ARGS__)
// (section, format, ...)
#define EZ_PROFILER_GPU_SCOPE(apSection, ...) EZ_PROFILER_GPU_SCOPE_KEY(nullptr, apSection, __VA_ARGS__)
// Once per frame, on the thread of each context.
#define EZ_PROFILER_GPU_RESOLVE()                                                       \
    do {                                                                                \
        if (auto* pEzProfilerGpu = ::ez::profiler::GpuTrack::getCurrent()) {            \
            pEzProfilerGpu->resolve();                                                  \
        }                                                                               \
    } while (false)

#else

#define EZ_PROFILER_GPU_SCOPE_KEY(...) static_cast<void>(0)
#define EZ_PROFILER_GPU_SCOPE(...) static_cast<void>(0)
#define EZ_PROFILER_GPU_RESOLVE() static_cast<void>(0)

#endif
// ---- end ezProfiler/gpu.hpp ----

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#if defined(_WIN32)
#define EZ_PROFILER_GL_CALL __stdcall
#else
#define EZ_PROFILER_GL_CALL
#endif

namespace ez {
namespace profiler {

class GlTrack : public GpuTrack {
private:
    enum GlEnum : uint32_t {
        GlEnum_QueryCounterBits = 0x8864U,
        GlEnum_QueryResult = 0x8866U,
        GlEnum_QueryResultAvailable = 0x8867U,
        GlEnum_Timestamp = 0x8E28U
    };
    struct Functions {
        void(EZ_PROFILER_GL_CALL* pDeleteQueries)(int32_t, const uint32_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGenQueries)(int32_t, uint32_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGetInteger64v)(uint32_t, int64_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGetQueryObjectiv)(uint32_t, uint32_t, int32_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGetQueryObjectui64v)(uint32_t, uint32_t, uint64_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGetQueryiv)(uint32_t, uint32_t, int32_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pQueryCounter)(uint32_t, uint32_t){nullptr};
    };

private:
    const Functions m_functions;
    std::vector<uint32_t> m_queries;

public:
    // For the context that is current, whose track becomes the current one of the thread.
    // aLoader(name) gives the address of a function. null : this context measures no time,
    // apoError says why.
    template <typename TLoader>
    static std::unique_ptr<GlTrack> create(
        const std::string& aName, TLoader aLoader, Profiler& aProfiler = Profiler::ref(), std::string* apoError = nullptr) {
        std::unique_ptr<GlTrack> pTrack;
        Functions functions;
        const char* const pMissing = m_load(functions, aLoader);
        if (pMissing != nullptr) {
            m_setError(apoError, std::string("no ") + pMissing + ", OpenGL 3.3 or GL_ARB_timer_query is needed");
            return pTrack;
        }
        int32_t bitCount = 0;
        functions.pGetQueryiv(GlEnum_Timestamp, GlEnum_QueryCounterBits, &bitCount);  // a loader may give a function the context has not
        if (bitCount <= 0) {
            m_setError(apoError, "this context has no timestamp");
            return pTrack;
        }
        pTrack.reset(new GlTrack(aProfiler, aName, functions));
        setCurrent(pTrack.get());
        return pTrack;
    }

public:
    // Its context current, the last times are waited for and its timers are freed.
    // Otherwise they go with the context.
    ~GlTrack() override {
        if (getCurrent() == this) {
            finish();
            m_functions.pDeleteQueries(static_cast<int32_t>(m_queries.size()), m_queries.data());
        }
    }

protected:
    void m_writeTimer(size_t aTimerIdx) override {
        m_functions.pQueryCounter(m_queries[aTimerIdx], GlEnum_Timestamp);
    }
    bool m_readTimer(size_t aTimerIdx, bool aWait, uint64_t& aoTime) override {
        const auto query = m_queries[aTimerIdx];
        if (!aWait) {
            int32_t available = 0;
            m_functions.pGetQueryObjectiv(query, GlEnum_QueryResultAvailable, &available);
            if (available == 0) {
                return false;
            }
        }
        m_functions.pGetQueryObjectui64v(query, GlEnum_QueryResult, &aoTime);
        return true;
    }
    bool m_readClocks(uint64_t& aoCpuTime, uint64_t& aoGpuTime) override {
        return m_matchClocks(
            [this](uint64_t& aoTime) {
                int64_t gpuTime = 0;
                m_functions.pGetInteger64v(GlEnum_Timestamp, &gpuTime);
                aoTime = static_cast<uint64_t>(gpuTime);
                return gpuTime != 0;
            },
            aoCpuTime,
            aoGpuTime);
    }

private:
    GlTrack(Profiler& aProfiler, const std::string& aName, const Functions& aFunctions)
        : GpuTrack(aProfiler, aName), m_functions(aFunctions), m_queries(m_getTimerCount(), 0U) {
        m_functions.pGenQueries(static_cast<int32_t>(m_queries.size()), m_queries.data());
    }

    static void m_setError(std::string* apoError, const std::string& aError) {
        if (apoError != nullptr) {
            *apoError = aError;
        }
    }
    template <typename TFunction, typename TLoader>
    static bool m_loadOne(TFunction& aoFunction, TLoader& aLoader, const char* apName) {
        aoFunction = reinterpret_cast<TFunction>(aLoader(apName));
        return aoFunction != nullptr;
    }
    // The name of the first one that is missing, null = all are there.
    template <typename TLoader>
    static const char* m_load(Functions& aoFunctions, TLoader& aLoader) {
        const char* pName = nullptr;
        const bool loaded = m_loadOne(aoFunctions.pDeleteQueries, aLoader, pName = "glDeleteQueries") &&
            m_loadOne(aoFunctions.pGenQueries, aLoader, pName = "glGenQueries") &&
            m_loadOne(aoFunctions.pGetInteger64v, aLoader, pName = "glGetInteger64v") &&
            m_loadOne(aoFunctions.pGetQueryObjectiv, aLoader, pName = "glGetQueryObjectiv") &&
            m_loadOne(aoFunctions.pGetQueryObjectui64v, aLoader, pName = "glGetQueryObjectui64v") &&
            m_loadOne(aoFunctions.pGetQueryiv, aLoader, pName = "glGetQueryiv") &&
            m_loadOne(aoFunctions.pQueryCounter, aLoader, pName = "glQueryCounter");
        return loaded ? nullptr : pName;
    }
};

}  // namespace profiler
}  // namespace ez
// ---- end ezProfiler/opengl.hpp ----
// ---- begin ezProfiler/vulkan.hpp ----


// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// The zones of a vulkan queue (gpu.hpp says how to write them). No header of vulkan is
// asked for : the handles are the ones of the app, the functions come from its loader.
// The device is created with :
// - the feature hostQueryReset, of Vulkan 1.2 or VK_EXT_host_query_reset ;
// - the extension VK_KHR_calibrated_timestamps, or VK_EXT_calibrated_timestamps.
//
//   ez::profiler::VkTrackInfo info;
//   info.pDevice = device;
//   info.timestampPeriod = properties.limits.timestampPeriod;           // VkPhysicalDeviceProperties
//   info.timestampValidBits = families[queueFamily].timestampValidBits;  // VkQueueFamilyProperties
//   std::string error;
//   auto pTrack = ez::profiler::VkTrack::create(
//       "gpu", info, [device](const char* apName) { return vkGetDeviceProcAddr(device, apName); }, ez::profiler::Profiler::ref(), &error);
//   ...
//   vkBeginCommandBuffer(commandBuffer, &beginInfo);
//   pTrack->setCommandBuffer(commandBuffer);  // the zones are written there from now on
//   ...
//   pTrack->setCommandBuffer(nullptr);
//   vkEndCommandBuffer(commandBuffer);
//   vkQueueSubmit(...);
//   EZ_PROFILER_GPU_RESOLVE();
//   ...
//   pTrack.reset();  // the gpu is done with its command buffers, the device is still there
//
// A track is what one thread writes for one queue, in the order of its submissions. Another
// thread, or another queue, has its own.

// gpu.hpp : inlined above

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#if defined(_WIN32)
#define EZ_PROFILER_VK_CALL __stdcall
#else
#define EZ_PROFILER_VK_CALL
#endif

namespace ez {
namespace profiler {

// What the app knows of its queue.
struct VkTrackInfo {
    void* pDevice{nullptr};         // VkDevice
    float timestampPeriod{};        // VkPhysicalDeviceLimits : the nanoseconds of a tick
    uint32_t timestampValidBits{};  // VkQueueFamilyProperties, 0 = this queue measures no time
};

class VkTrack : public GpuTrack {
private:
    enum VkEnum : int32_t {
        VkEnum_Success = 0,
        VkEnum_QueryTypeTimestamp = 2,
        VkEnum_StructureTypeQueryPoolCreateInfo = 11,
        VkEnum_TimeDomainDevice = 0,
        VkEnum_StructureTypeCalibratedTimestampInfo = 1000184000
    };
    enum VkFlag : uint32_t {
        VkFlag_QueryResult64 = 0x1U,
        VkFlag_QueryResultWithAvailability = 0x4U,
        VkFlag_PipelineStageBottomOfPipe = 0x2000U
    };
    typedef uint64_t QueryPool;  // a VkQueryPool is a pointer or 64 bits, by the processor : the same argument
    struct QueryPoolCreateInfo {
        int32_t sType;
        const void* pNext;
        uint32_t flags;
        int32_t queryType;
        uint32_t queryCount;
        uint32_t pipelineStatistics;
    };
    struct CalibratedTimestampInfo {
        int32_t sType;
        const void* pNext;
        int32_t timeDomain;
    };
    struct Functions {  // a void* is a handle, or one of the structures above
        void(EZ_PROFILER_VK_CALL* pCmdWriteTimestamp)(void*, uint32_t, QueryPool, uint32_t){nullptr};
        int32_t(EZ_PROFILER_VK_CALL* pCreateQueryPool)(void*, const void*, const void*, QueryPool*){nullptr};
        void(EZ_PROFILER_VK_CALL* pDestroyQueryPool)(void*, QueryPool, const void*){nullptr};
        int32_t(EZ_PROFILER_VK_CALL* pGetCalibratedTimestamps)(void*, uint32_t, const void*, uint64_t*, uint64_t*){nullptr};
        int32_t(EZ_PROFILER_VK_CALL* pGetQueryPoolResults)(void*, QueryPool, uint32_t, uint32_t, size_t, void*, uint64_t, uint32_t){nullptr};
        void(EZ_PROFILER_VK_CALL* pResetQueryPool)(void*, QueryPool, uint32_t, uint32_t){nullptr};
    };

private:
    const Functions m_functions;
    const VkTrackInfo m_info;
    QueryPool m_pool{};
    void* m_pCommandBuffer{nullptr};
    // --- the counter of the gpu, followed through its turns ---
    uint64_t m_lastTicks{};
    int64_t m_tickCount{};  // from the first time read
    bool m_ticksKnown{false};

public:
    // Its track becomes the current one of the thread. aLoader(name) gives the address of a
    // function of the device. null : this queue is not measured, apoError says why.
    template <typename TLoader>
    static std::unique_ptr<VkTrack> create(const std::string& aName, const VkTrackInfo& aInfo, TLoader aLoader, Profiler& aProfiler = Profiler::ref(),
        std::string* apoError = nullptr) {
        std::unique_ptr<VkTrack> pTrack;
        if ((aInfo.timestampValidBits == 0U) || !(aInfo.timestampPeriod > 0.0f)) {
            m_setError(apoError, "this queue has no timestamp");
            return pTrack;
        }
        Functions functions;
        const char* const pMissing = m_load(functions, aLoader);
        if (pMissing != nullptr) {
            m_setError(apoError, std::string("no ") + pMissing);
            return pTrack;
        }
        pTrack.reset(new VkTrack(aProfiler, aName, aInfo, functions));
        if (!pTrack->m_createPool()) {
            m_setError(apoError, "the query pool is refused");
            pTrack.reset();
            return pTrack;
        }
        setCurrent(pTrack.get());
        return pTrack;
    }

public:
    // The gpu is done with all that was written. The current track of the thread reads its
    // last times first.
    ~VkTrack() override {
        if (m_pool == 0U) {
            return;
        }
        if (getCurrent() == this) {
            finish();
        }
        m_functions.pDestroyQueryPool(m_info.pDevice, m_pool, nullptr);
    }
    // Where the zones are written, a VkCommandBuffer that is recording. null = nowhere, a zone
    // is nothing then. To say at each command buffer, null before the end of its recording.
    // A command buffer is sent once, a zone may begin in one and end in the next one.
    void setCommandBuffer(void* apCommandBuffer) {
        m_pCommandBuffer = apCommandBuffer;
    }

protected:
    bool m_canWrite() const override {
        return m_pCommandBuffer != nullptr;
    }
    // Cleared by the cpu : until the gpu writes it, it is never read as the time of its last use.
    void m_writeTimer(size_t aTimerIdx) override {
        const auto query = static_cast<uint32_t>(aTimerIdx);
        m_functions.pResetQueryPool(m_info.pDevice, m_pool, query, 1U);
        m_functions.pCmdWriteTimestamp(m_pCommandBuffer, VkFlag_PipelineStageBottomOfPipe, m_pool, query);
    }
    // Looked at from time to time : vulkan would wait for ever for commands that were never sent.
    bool m_readTimer(size_t aTimerIdx, bool aWait, uint64_t& aoTime) override {
        const auto pause = std::chrono::microseconds(50);
        const auto query = static_cast<uint32_t>(aTimerIdx);
        const auto start = std::chrono::steady_clock::now();
        const auto maxWait = std::chrono::nanoseconds(m_getMaxWait());
        while (!m_readQuery(query, aoTime)) {
            if (!aWait || ((std::chrono::steady_clock::now() - start) > maxWait)) {
                return false;
            }
            std::this_thread::sleep_for(pause);
        }
        return true;
    }
    bool m_readClocks(uint64_t& aoCpuTime, uint64_t& aoGpuTime) override {
        uint64_t ticks = 0U;
        const bool matched = m_matchClocks(
            [this](uint64_t& aoTicks) {
                CalibratedTimestampInfo info = {VkEnum_StructureTypeCalibratedTimestampInfo, nullptr, VkEnum_TimeDomainDevice};
                uint64_t deviation = 0U;
                return m_functions.pGetCalibratedTimestamps(m_info.pDevice, 1U, &info, &aoTicks, &deviation) == VkEnum_Success;
            },
            aoCpuTime,
            ticks);
        if (matched) {
            aoGpuTime = m_toNanoseconds(ticks);
        }
        return matched;
    }

private:
    VkTrack(Profiler& aProfiler, const std::string& aName, const VkTrackInfo& aInfo, const Functions& aFunctions)
        : GpuTrack(aProfiler, aName), m_functions(aFunctions), m_info(aInfo) {}

    bool m_createPool() {
        QueryPoolCreateInfo info = {};
        info.sType = VkEnum_StructureTypeQueryPoolCreateInfo;
        info.queryType = VkEnum_QueryTypeTimestamp;
        info.queryCount = static_cast<uint32_t>(m_getTimerCount());
        return (m_functions.pCreateQueryPool(m_info.pDevice, &info, nullptr, &m_pool) == VkEnum_Success) && (m_pool != 0U);
    }
    bool m_readQuery(uint32_t aQuery, uint64_t& aoTime) {
        uint64_t values[2] = {0U, 0U};  // the ticks, then if they are there
        const auto result = m_functions.pGetQueryPoolResults(m_info.pDevice, m_pool, aQuery, 1U, sizeof(values), values, sizeof(values),
            VkFlag_QueryResult64 | VkFlag_QueryResultWithAvailability);
        if ((result != VkEnum_Success) || (values[1] == 0U)) {
            return false;
        }
        aoTime = m_toNanoseconds(values[0]);
        return true;
    }
    // From the first time read, it wraps when before it. The counter starts again from zero
    // past its valid bits : two times less than half a turn apart are told in their order.
    uint64_t m_toNanoseconds(uint64_t aTicks) {
        if (!m_ticksKnown) {
            m_ticksKnown = true;
            m_lastTicks = aTicks;
        }
        const auto unusedBits = 64U - ((m_info.timestampValidBits < 64U) ? m_info.timestampValidBits : 64U);
        const auto forward = ((aTicks - m_lastTicks) << unusedBits) >> unusedBits;
        const auto backward = ((m_lastTicks - aTicks) << unusedBits) >> unusedBits;
        m_tickCount += (forward <= backward) ? static_cast<int64_t>(forward) : -static_cast<int64_t>(backward);
        m_lastTicks = aTicks;
        return static_cast<uint64_t>(static_cast<int64_t>(static_cast<double>(m_tickCount) * static_cast<double>(m_info.timestampPeriod)));
    }

    static void m_setError(std::string* apoError, const std::string& aError) {
        if (apoError != nullptr) {
            *apoError = aError;
        }
    }
    template <typename TFunction, typename TLoader>
    static bool m_loadOne(TFunction& aoFunction, TLoader& aLoader, const char* apName) {
        aoFunction = reinterpret_cast<TFunction>(aLoader(apName));
        return aoFunction != nullptr;
    }
    // What is missing, null = all are there.
    template <typename TLoader>
    static const char* m_load(Functions& aoFunctions, TLoader& aLoader) {
        const char* pName = nullptr;
        const bool loaded = m_loadOne(aoFunctions.pCmdWriteTimestamp, aLoader, pName = "vkCmdWriteTimestamp") &&
            m_loadOne(aoFunctions.pCreateQueryPool, aLoader, pName = "vkCreateQueryPool") &&
            m_loadOne(aoFunctions.pDestroyQueryPool, aLoader, pName = "vkDestroyQueryPool") &&
            m_loadOne(aoFunctions.pGetQueryPoolResults, aLoader, pName = "vkGetQueryPoolResults");
        if (!loaded) {
            return pName;
        }
        if (!m_loadOne(aoFunctions.pResetQueryPool, aLoader, "vkResetQueryPool") &&
            !m_loadOne(aoFunctions.pResetQueryPool, aLoader, "vkResetQueryPoolEXT")) {
            return "vkResetQueryPool, Vulkan 1.2 or VK_EXT_host_query_reset is needed, with its feature hostQueryReset";
        }
        if (!m_loadOne(aoFunctions.pGetCalibratedTimestamps, aLoader, "vkGetCalibratedTimestampsKHR") &&
            !m_loadOne(aoFunctions.pGetCalibratedTimestamps, aLoader, "vkGetCalibratedTimestampsEXT")) {
            return "vkGetCalibratedTimestampsKHR, the extension VK_KHR_calibrated_timestamps or VK_EXT_calibrated_timestamps is needed";
        }
        return nullptr;
    }
};

}  // namespace profiler
}  // namespace ez
// ---- end ezProfiler/vulkan.hpp ----
// ---- end ezProfiler/all.hpp ----
