#pragma once

#include <testClock.h>

#include <ezlibs/ezProfiler/gpu.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// A gpu the test drives by hand : it is late on the cpu, has its own clock, and runs
// what it was asked only when the test says so.
class TestGpuTrack : public ez::profiler::GpuTrack {
private:
    struct Timer {
        uint64_t time;
        bool done;
    };
    std::vector<Timer> m_timers;
    std::vector<size_t> m_asked;  // not run yet, in their order

public:
    uint64_t clock{};  // its own time, in nanoseconds
    uint32_t timerCount{};
    uint32_t waitCount{};

public:
    TestGpuTrack(ez::profiler::Profiler& aProfiler, const std::string& aName, uint64_t aClock)
        : GpuTrack(aProfiler, aName), m_timers(m_getTimerCount(), Timer{0U, false}), clock(aClock) {
        setCurrent(this);
    }
    ~TestGpuTrack() override {
        if (getCurrent() == this) {
            finish();
        }
    }
    // The two clocks go on together.
    void advance(uint64_t aNanoseconds) {
        TestClock::advance(aNanoseconds);
        clock += aNanoseconds;
    }
    // The next commands take that long each, up to the next timer.
    void run(size_t aTimerCount, uint64_t aNanoseconds) {
        for (size_t idx = 0U; (idx < aTimerCount) && !m_asked.empty(); ++idx) {
            advance(aNanoseconds);
            m_timers[m_asked.front()] = Timer{clock, true};
            m_asked.erase(m_asked.begin());
        }
    }

protected:
    void m_writeTimer(size_t aTimerIdx) override {
        m_timers[aTimerIdx].done = false;
        m_asked.push_back(aTimerIdx);
        ++timerCount;
    }
    bool m_readTimer(size_t aTimerIdx, bool aWait, uint64_t& aoTime) override {
        if (!m_timers[aTimerIdx].done) {
            if (!aWait) {
                return false;
            }
            ++waitCount;
            while (!m_timers[aTimerIdx].done) {
                run(1U, 10U);
            }
        }
        aoTime = m_timers[aTimerIdx].time;
        return true;
    }
    bool m_readClocks(uint64_t& aoCpuTime, uint64_t& aoGpuTime) override {
        aoCpuTime = m_readCpuClock();
        aoGpuTime = clock;
        return true;
    }
};
