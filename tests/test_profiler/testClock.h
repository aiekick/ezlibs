#pragma once

#include <ezlibs/ezProfiler/ezProfiler.hpp>

#include <atomic>
#include <cstdint>

// A clock the test moves by hand : the times of the zones are the ones it says.
class TestClock {
public:
    static std::atomic<uint64_t>& now() {
        static std::atomic<uint64_t> s_now{0U};
        return s_now;
    }
    static uint64_t read() {
        return now().load();
    }
    static void advance(uint64_t aNanoseconds) {
        now().fetch_add(aNanoseconds);
    }
    static ez::profiler::Settings settings() {
        ez::profiler::Settings settings;
        settings.pClock = &TestClock::read;
        return settings;
    }
};

// The profiler of the macros for the time of a test, recording.
class TestProfilerInUse {
public:
    ez::profiler::Profiler profiler;

public:
    explicit TestProfilerInUse(const ez::profiler::Settings& aSettings = TestClock::settings()) : profiler(aSettings) {
        ez::profiler::Profiler::setCurrent(&profiler);
        profiler.setActive(true);
    }
    ~TestProfilerInUse() {
        ez::profiler::Profiler::setCurrent(nullptr);
    }
};
