#include <TestEzProfilerSwitch.h>

#include <testClock.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezProfiler/ezProfiler.hpp>

#include <string>

bool TestEzProfilerSwitch_OffByDefault() {
    ez::profiler::Profiler profiler(TestClock::settings());
    ez::profiler::Profiler::setCurrent(&profiler);
    CTEST_ASSERT(!profiler.isActive());
    CTEST_ASSERT(!profiler.isRecording());
    {
        EZ_PROFILER_FRAME("app", "frame");
        EZ_PROFILER_SCOPE("app", "zone");
    }
    profiler.collect();
    CTEST_ASSERT(profiler.getTracks().empty());
    CTEST_ASSERT(profiler.getFrames().empty());
    ez::profiler::Profiler::setCurrent(nullptr);
    // the default one is off too, and always the same
    CTEST_ASSERT(!ez::profiler::Profiler::ref().isRecording());
    CTEST_ASSERT(&ez::profiler::Profiler::ref() == &ez::profiler::Profiler::ref());
    return true;
}

bool TestEzProfilerSwitch_OffLooksAtNothing() {
    TestProfilerInUse inUse;
    int32_t callCount = 0;
    const auto makeName = [&callCount]() {
        ++callCount;
        return "name";
    };
    inUse.profiler.setActive(false);
    {
        EZ_PROFILER_SCOPE("app", "%s", makeName());
    }
    CTEST_ASSERT(callCount == 0);
    inUse.profiler.setActive(true);
    {
        EZ_PROFILER_SCOPE("app", "%s", makeName());
    }
    CTEST_ASSERT(callCount == 1);
    return true;
}

// the scopes written without the macros obey the switch too
bool TestEzProfilerSwitch_OffScopeWritesNothing() {
    TestProfilerInUse inUse;
    const auto write = [&inUse]() {
        ez::profiler::Scope frame;
        frame.beginFrame(inUse.profiler, "app", "frame");
        ez::profiler::Scope zone;
        zone.begin(inUse.profiler, nullptr, "app", "zone");
    };
    write();
    inUse.profiler.setPaused(true);
    write();
    inUse.profiler.setPaused(false);
    inUse.profiler.setActive(false);
    write();
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks().size() == 1U);
    CTEST_ASSERT(inUse.profiler.getTracks()[0].trees.size() == 1U);
    return true;
}

bool TestEzProfilerSwitch_PauseEndsTheFrame() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_FRAME("app", "frame");
        {
            EZ_PROFILER_SCOPE("app", "before");
        }
        inUse.profiler.setPaused(true);  // the click on a button, in the middle of the frame
        CTEST_ASSERT(inUse.profiler.isPaused());
        CTEST_ASSERT(inUse.profiler.isRecording());
        {
            EZ_PROFILER_SCOPE("app", "after");
        }
    }
    CTEST_ASSERT(!inUse.profiler.isRecording());
    {
        EZ_PROFILER_FRAME("app", "frame");
    }
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getFrames().size() == 1U);
    CTEST_ASSERT(inUse.profiler.getTracks()[0].trees.size() == 1U);
    CTEST_ASSERT(inUse.profiler.getTracks()[0].trees[0].zones.size() == 3U);  // the frame is whole
    // closed then open again, the pause stays
    inUse.profiler.setActive(false);
    inUse.profiler.setActive(true);
    CTEST_ASSERT(!inUse.profiler.isRecording());
    inUse.profiler.setPaused(false);
    CTEST_ASSERT(inUse.profiler.isRecording());
    // and the past is still there
    CTEST_ASSERT(inUse.profiler.getFrames().size() == 1U);
    return true;
}

bool TestEzProfilerSwitch_StartInsideAFrame() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_FRAME("app", "frame");
    }
    inUse.profiler.setActive(false);
    {
        EZ_PROFILER_FRAME("app", "frame");
        inUse.profiler.setActive(true);
        EZ_PROFILER_SCOPE("app", "half");  // its frame was not measured
    }
    {
        EZ_PROFILER_FRAME("app", "frame");
    }
    inUse.profiler.collect();
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(inUse.profiler.getFrames().size() == 2U);
    CTEST_ASSERT(track.getTreesOfFrame(0U).size() == 1U);
    CTEST_ASSERT(track.getTreesOfFrame(0U)[0]->zones[0].pLabel->name == "half");
    CTEST_ASSERT(track.getTreesOfFrame(1U).size() == 1U);
    CTEST_ASSERT(track.getTreesOfFrame(2U).size() == 1U);
    return true;
}

bool TestEzProfilerSwitch_ClearWithOpenZones() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_SCOPE("app", "around");
        inUse.profiler.collect();
        inUse.profiler.clear();
        CTEST_ASSERT(inUse.profiler.getTracks()[0].running.zones.empty());
        EZ_PROFILER_SCOPE("app", "inside");
        TestClock::advance(2U);
    }
    {
        EZ_PROFILER_FRAME("app", "frame");
    }
    inUse.profiler.collect();
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(track.trees.size() == 2U);
    CTEST_ASSERT(track.trees[0].zones.size() == 1U);
    CTEST_ASSERT(track.trees[0].zones[0].pLabel->name == "inside");
    CTEST_ASSERT(track.trees[1].zones[0].pLabel->name == "frame");
    CTEST_ASSERT(track.running.zones.empty());
    inUse.profiler.clear();
    CTEST_ASSERT(inUse.profiler.getFrames().empty());
    CTEST_ASSERT(inUse.profiler.getTracks()[0].zoneCount == 0U);
    return true;
}

// in stripped.cpp, built with EZ_PROFILER_STRIP
int32_t runStripped();

bool TestEzProfilerSwitch_Stripped() {
    TestProfilerInUse inUse;
    CTEST_ASSERT(runStripped() == 0);
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks().empty());
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzProfilerSwitch(const std::string& vTest) {
    IfTestExist(TestEzProfilerSwitch_OffByDefault);
    else IfTestExist(TestEzProfilerSwitch_OffLooksAtNothing);
    else IfTestExist(TestEzProfilerSwitch_OffScopeWritesNothing);
    else IfTestExist(TestEzProfilerSwitch_PauseEndsTheFrame);
    else IfTestExist(TestEzProfilerSwitch_StartInsideAFrame);
    else IfTestExist(TestEzProfilerSwitch_ClearWithOpenZones);
    else IfTestExist(TestEzProfilerSwitch_Stripped);
    return false;
}
