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

#include "recorder.hpp"
#include "track.hpp"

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
