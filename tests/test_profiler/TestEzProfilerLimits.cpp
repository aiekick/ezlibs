#include <TestEzProfilerLimits.h>

#include <testClock.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezProfiler/ezProfiler.hpp>

#include <string>

static void nest(uint32_t aDepth) {
    EZ_PROFILER_SCOPE("nest", "level");
    TestClock::advance(1U);
    if (aDepth > 1U) {
        nest(aDepth - 1U);
    }
}

bool TestEzProfilerLimits_FullRing() {
    auto settings = TestClock::settings();
    settings.eventsPerThread = 16U;
    TestProfilerInUse inUse(settings);
    nest(100U);  // 16 events : 8 zones and their 8 ends, never a zone without its end
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks()[0].trees.size() == 1U);
    CTEST_ASSERT(inUse.profiler.getTracks()[0].trees[0].zones.size() == 8U);
    CTEST_ASSERT(inUse.profiler.getTracks()[0].droppedZones == 92U);
    CTEST_ASSERT(inUse.profiler.getTracks()[0].running.zones.empty());
    // the room comes back with the collect, and what is inside a lost zone is lost with it
    {
        EZ_PROFILER_SCOPE("ring", "root");
        for (int32_t idx = 0; idx < 7; ++idx) {
            EZ_PROFILER_SCOPE("ring", "filler");
        }
        EZ_PROFILER_SCOPE("ring", "lost");
        inUse.profiler.collect();
        EZ_PROFILER_SCOPE("ring", "inside the lost one");
    }
    nest(3U);
    inUse.profiler.collect();
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(track.trees.size() == 3U);
    CTEST_ASSERT(track.trees[1].zones.size() == 8U);
    CTEST_ASSERT(track.trees[2].zones.size() == 3U);
    CTEST_ASSERT(track.droppedZones == 94U);
    return true;
}

bool TestEzProfilerLimits_HugeTree() {
    auto settings = TestClock::settings();
    settings.maxZonesPerTrack = 10U;
    TestProfilerInUse inUse(settings);
    nest(25U);
    nest(4U);
    inUse.profiler.collect();
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(track.droppedZones == 15U);
    CTEST_ASSERT(track.trees.size() == 1U);  // the last one is always kept
    CTEST_ASSERT(track.trees[0].zones.size() == 4U);
    CTEST_ASSERT(track.trees[0].zones[0].getDuration() == 4U);
    return true;
}

bool TestEzProfilerLimits_Settings() {
    ez::profiler::Settings settings;
    settings.averageFrames = 0U;
    settings.eventsPerThread = 0U;
    settings.gpuClockPeriod = 0U;
    settings.gpuTimers = 0U;
    settings.maxEndedTracks = 0U;
    settings.maxFrames = 0U;
    settings.maxGpuWait = 0U;
    settings.maxNameLength = 0U;
    settings.maxNamesPerThread = 0U;
    settings.maxZonesPerTrack = 0U;
    TestProfilerInUse inUse(settings);
    const auto clamped = inUse.profiler.getSettings();
    CTEST_ASSERT(clamped.averageFrames == 1U);
    CTEST_ASSERT(clamped.eventsPerThread == 16U);
    CTEST_ASSERT(clamped.gpuClockPeriod == 1U);
    CTEST_ASSERT(clamped.gpuTimers == 4U);
    CTEST_ASSERT(clamped.maxFrames == 1U);
    CTEST_ASSERT(clamped.maxGpuWait == 1U);
    CTEST_ASSERT(clamped.maxNameLength == 8U);
    CTEST_ASSERT(clamped.maxNamesPerThread == 1U);
    CTEST_ASSERT(clamped.maxZonesPerTrack == 1U);
    // the smallest of everything still works, on the real clock
    for (int32_t frameIdx = 0; frameIdx < 10; ++frameIdx) {
        {
            EZ_PROFILER_FRAME("app", "frame");
            nest(3U);
        }
        inUse.profiler.collect();
    }
    CTEST_ASSERT(inUse.profiler.getFrames().size() == 1U);
    CTEST_ASSERT(inUse.profiler.getTracks()[0].trees.size() == 1U);
    settings.averageFrames = UINT32_MAX;
    settings.eventsPerThread = UINT32_MAX;
    settings.gpuTimers = UINT32_MAX;
    settings.maxFrames = UINT32_MAX;
    inUse.profiler.setSettings(settings);
    CTEST_ASSERT(inUse.profiler.getSettings().averageFrames < UINT32_MAX);
    CTEST_ASSERT(inUse.profiler.getSettings().eventsPerThread < UINT32_MAX);
    CTEST_ASSERT(inUse.profiler.getSettings().gpuTimers < UINT32_MAX);
    CTEST_ASSERT(inUse.profiler.getSettings().maxFrames < UINT32_MAX);
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzProfilerLimits(const std::string& vTest) {
    IfTestExist(TestEzProfilerLimits_FullRing);
    else IfTestExist(TestEzProfilerLimits_HugeTree);
    else IfTestExist(TestEzProfilerLimits_Settings);
    return false;
}
