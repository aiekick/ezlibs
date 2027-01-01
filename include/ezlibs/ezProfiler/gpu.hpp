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

#include "ezProfiler.hpp"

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
