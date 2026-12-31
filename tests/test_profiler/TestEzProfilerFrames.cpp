#include <TestEzProfilerFrames.h>

#include <testClock.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezProfiler/ezProfiler.hpp>

#include <string>

static void runFrame(uint64_t aWork, uint64_t aPass) {
    EZ_PROFILER_FRAME("app", "frame");
    TestClock::advance(aWork);
    EZ_PROFILER_SCOPE("render", "pass");
    TestClock::advance(aPass);
}

bool TestEzProfilerFrames_Numbers() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_SCOPE("app", "boot");
    }
    runFrame(10U, 5U);
    {
        EZ_PROFILER_SCOPE("app", "swap");  // after its frame, still of it
    }
    runFrame(20U, 5U);
    inUse.profiler.collect();
    const auto& frames = inUse.profiler.getFrames();
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(frames.size() == 2U);
    CTEST_ASSERT((frames[0].number == 1U) && (frames[1].number == 2U));
    CTEST_ASSERT((frames[0].end - frames[0].begin) == 15U);
    CTEST_ASSERT((frames[1].end - frames[1].begin) == 25U);
    CTEST_ASSERT(frames[0].trackId == track.id);
    CTEST_ASSERT(track.getTreesOfFrame(0U).size() == 1U);
    CTEST_ASSERT(track.getTreesOfFrame(0U)[0]->zones[0].pLabel->name == "boot");
    CTEST_ASSERT(track.getTreesOfFrame(1U).size() == 2U);
    CTEST_ASSERT(track.getTreesOfFrame(1U)[1]->zones[0].pLabel->name == "swap");
    CTEST_ASSERT(track.getTreesOfFrame(2U).size() == 1U);
    CTEST_ASSERT(track.getTreesOfFrame(3U).empty());
    return true;
}

bool TestEzProfilerFrames_NestedIsAZone() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_FRAME("app", "frame");
        runFrame(1U, 1U);
    }
    {
        EZ_PROFILER_SCOPE("app", "around");
        runFrame(1U, 1U);
    }
    runFrame(1U, 1U);
    inUse.profiler.collect();
    const auto& trees = inUse.profiler.getTracks()[0].trees;
    CTEST_ASSERT(inUse.profiler.getFrames().size() == 2U);
    CTEST_ASSERT(trees.size() == 3U);
    CTEST_ASSERT(trees[0].zones.size() == 3U);
    CTEST_ASSERT(trees[1].zones.size() == 3U);
    CTEST_ASSERT(trees[2].frame == 2U);
    return true;
}

bool TestEzProfilerFrames_History() {
    auto settings = TestClock::settings();
    settings.maxFrames = 5U;
    TestProfilerInUse inUse(settings);
    for (int32_t frameIdx = 0; frameIdx < 20; ++frameIdx) {
        runFrame(10U, 10U);
        TestClock::advance(1U);
        inUse.profiler.collect();
    }
    CTEST_ASSERT(inUse.profiler.getFrames().size() == 5U);
    CTEST_ASSERT(inUse.profiler.getFrames().front().number == 16U);
    CTEST_ASSERT(inUse.profiler.getFrames().back().number == 20U);
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(track.trees.size() == 5U);
    CTEST_ASSERT(track.trees.front().frame == 16U);
    CTEST_ASSERT(track.zoneCount == 10U);
    // a shorter past, from the next collect
    settings.maxFrames = 2U;
    inUse.profiler.setSettings(settings);
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getFrames().size() == 2U);
    CTEST_ASSERT(inUse.profiler.getTracks()[0].trees.size() == 2U);
    return true;
}

bool TestEzProfilerFrames_NoFrameIsBounded() {
    auto settings = TestClock::settings();
    settings.maxZonesPerTrack = 10U;
    TestProfilerInUse inUse(settings);
    for (int32_t idx = 0; idx < 100; ++idx) {
        EZ_PROFILER_SCOPE("job", "step");
        EZ_PROFILER_SCOPE("job", "inside");
        TestClock::advance(1U);
    }
    inUse.profiler.collect();
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(inUse.profiler.getFrames().empty());
    CTEST_ASSERT(track.trees.size() == 5U);
    CTEST_ASSERT(track.zoneCount == 10U);
    CTEST_ASSERT(track.averages.size() == 2U);  // without frames the calls are one zone
    return true;
}

bool TestEzProfilerFrames_Averages() {
    auto settings = TestClock::settings();
    settings.averageFrames = 4U;
    TestProfilerInUse inUse(settings);
    ez::profiler::Average average;
    CTEST_ASSERT(inUse.profiler.getTracks().empty());
    runFrame(10U, 100U);
    runFrame(20U, 200U);
    inUse.profiler.collect();
    const auto passId = inUse.profiler.getTracks()[0].trees[0].zones[1].id;
    CTEST_ASSERT(!inUse.profiler.getTracks()[0].getAverage(passId + 1U, average));
    // two frames : the average of two, not of a window half empty
    CTEST_ASSERT(inUse.profiler.getTracks()[0].getAverage(passId, average));
    CTEST_ASSERT(average.count == 2U);
    CTEST_ASSERT(average.duration == 150U);
    CTEST_ASSERT(average.offset == 15U);
    for (int32_t frameIdx = 0; frameIdx < 3; ++frameIdx) {
        runFrame(40U, 40U);
    }
    inUse.profiler.collect();
    // a faster frame does not throw away the past : (200 + 40 + 40 + 40) / 4
    CTEST_ASSERT(inUse.profiler.getTracks()[0].getAverage(passId, average));
    CTEST_ASSERT(average.count == 4U);
    CTEST_ASSERT(average.duration == 80U);
    CTEST_ASSERT(average.minDuration == 40U);
    CTEST_ASSERT(average.maxDuration == 200U);
    // another window starts again
    settings.averageFrames = 1U;
    inUse.profiler.setSettings(settings);
    CTEST_ASSERT(!inUse.profiler.getTracks()[0].getAverage(passId, average));
    runFrame(1U, 7U);
    runFrame(1U, 9U);
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks()[0].getAverage(passId, average));
    CTEST_ASSERT((average.count == 1U) && (average.duration == 9U));
    return true;
}

bool TestEzProfilerFrames_AveragesForget() {
    auto settings = TestClock::settings();
    settings.maxFrames = 3U;
    TestProfilerInUse inUse(settings);
    for (int32_t frameIdx = 0; frameIdx < 2000; ++frameIdx) {
        {
            EZ_PROFILER_FRAME("app", "frame");
            EZ_PROFILER_SCOPE("render", "frame number %d", frameIdx);  // never the same
            TestClock::advance(1U);
        }
        TestClock::advance(1U);
        inUse.profiler.collect();
        CTEST_ASSERT(inUse.profiler.getTracks()[0].averages.size() < 200U);
    }
    // the one that is always there kept its average
    ez::profiler::Average average;
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(track.getAverage(track.trees.back().zones[0].id, average));
    CTEST_ASSERT(average.count == settings.averageFrames);
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzProfilerFrames(const std::string& vTest) {
    IfTestExist(TestEzProfilerFrames_Numbers);
    else IfTestExist(TestEzProfilerFrames_NestedIsAZone);
    else IfTestExist(TestEzProfilerFrames_History);
    else IfTestExist(TestEzProfilerFrames_NoFrameIsBounded);
    else IfTestExist(TestEzProfilerFrames_Averages);
    else IfTestExist(TestEzProfilerFrames_AveragesForget);
    return false;
}
