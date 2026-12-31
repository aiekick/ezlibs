#include <TestEzProfilerZones.h>

#include <testClock.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezProfiler/ezProfiler.hpp>

#include <string>

bool TestEzProfilerZones_Tree() {
    TestProfilerInUse inUse;
    const auto start = TestClock::read();
    {
        EZ_PROFILER_FRAME("app", "frame");
        TestClock::advance(10U);
        {
            EZ_PROFILER_SCOPE("render", "first");
            TestClock::advance(5U);
            {
                EZ_PROFILER_SCOPE("render", "inside");
                TestClock::advance(3U);
            }
        }
        {
            EZ_PROFILER_SCOPE("render", "second");
            TestClock::advance(7U);
        }
    }
    inUse.profiler.collect();
    const auto& tracks = inUse.profiler.getTracks();
    CTEST_ASSERT(tracks.size() == 1U);
    CTEST_ASSERT(tracks[0].trees.size() == 1U);
    CTEST_ASSERT(tracks[0].zoneCount == 4U);
    const auto& zones = tracks[0].trees[0].zones;
    CTEST_ASSERT(zones.size() == 4U);
    CTEST_ASSERT(zones[0].pLabel->name == "frame");
    CTEST_ASSERT(zones[0].pLabel->section == "app");
    CTEST_ASSERT(zones[0].begin == start);
    CTEST_ASSERT(zones[0].getDuration() == 25U);
    CTEST_ASSERT((zones[0].depth == 0U) && (zones[0].parent == 0U) && (zones[0].next == 4U));
    CTEST_ASSERT(zones[1].pLabel->name == "first");
    CTEST_ASSERT(zones[1].begin == (start + 10U));
    CTEST_ASSERT(zones[1].getDuration() == 8U);
    CTEST_ASSERT((zones[1].depth == 1U) && (zones[1].parent == 0U) && (zones[1].next == 3U));
    CTEST_ASSERT(zones[2].pLabel->name == "inside");
    CTEST_ASSERT(zones[2].getDuration() == 3U);
    CTEST_ASSERT((zones[2].depth == 2U) && (zones[2].parent == 1U) && (zones[2].next == 3U));
    CTEST_ASSERT(zones[3].pLabel->name == "second");
    CTEST_ASSERT(zones[3].getDuration() == 7U);
    CTEST_ASSERT((zones[3].depth == 1U) && (zones[3].parent == 0U) && (zones[3].next == 4U));
    return true;
}

bool TestEzProfilerZones_Labels() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_FRAME("app", "frame");
        for (int32_t idx = 0; idx < 200; ++idx) {  // more names than the first table holds
            EZ_PROFILER_SCOPE("node", "node %d", idx % 100);
        }
        EZ_PROFILER_SCOPE("ab", "c");
        EZ_PROFILER_SCOPE("a", "bc");
        EZ_PROFILER_SCOPE("percent", "100%%");
        EZ_PROFILER_SCOPE(nullptr, "no section");
    }
    inUse.profiler.collect();
    const auto& zones = inUse.profiler.getTracks()[0].trees[0].zones;
    CTEST_ASSERT(zones.size() == 205U);
    for (size_t idx = 0U; idx < 200U; ++idx) {
        CTEST_ASSERT(zones[idx + 1U].pLabel->name == ("node " + std::to_string(idx % 100U)));
        CTEST_ASSERT(zones[idx + 1U].pLabel == zones[(idx % 100U) + 1U].pLabel);  // one text for all its calls
    }
    CTEST_ASSERT((zones[201].pLabel->section == "ab") && (zones[201].pLabel->name == "c"));
    CTEST_ASSERT((zones[202].pLabel->section == "a") && (zones[202].pLabel->name == "bc"));
    CTEST_ASSERT(zones[203].pLabel->name == "100%");
    CTEST_ASSERT(zones[204].pLabel->section.empty());
    return true;
}

bool TestEzProfilerZones_LongName() {
    auto settings = TestClock::settings();
    settings.maxNameLength = 8U;
    TestProfilerInUse inUse(settings);
    {
        EZ_PROFILER_SCOPE("long", "0123456789");
    }
    {
        EZ_PROFILER_SCOPE("long", "%s", "abcdefgh");
    }
    {
        EZ_PROFILER_SCOPE("long", "%s", "abcdefg\xC3\xA9");  // the 8th byte is the half of a character
    }
    {
        EZ_PROFILER_SCOPE("long", "%s", "abcdef\xC3\xA9z");  // here the character is whole
    }
    {
        EZ_PROFILER_SCOPE("long", "abcdefg\xC3\xA9");  // the same cut, with nothing to format
    }
    inUse.profiler.collect();
    const auto& trees = inUse.profiler.getTracks()[0].trees;
    CTEST_ASSERT(trees.size() == 5U);
    CTEST_ASSERT(trees[4].zones[0].pLabel->name == "abcdefg");
    CTEST_ASSERT(trees[0].zones[0].pLabel->name == "01234567");
    CTEST_ASSERT(trees[1].zones[0].pLabel->name == "abcdefgh");
    CTEST_ASSERT(trees[2].zones[0].pLabel->name == "abcdefg");
    CTEST_ASSERT(trees[3].zones[0].pLabel->name == "abcdef\xC3\xA9");
    return true;
}

bool TestEzProfilerZones_TooManyNames() {
    auto settings = TestClock::settings();
    settings.maxNamesPerThread = 3U;
    TestProfilerInUse inUse(settings);
    for (int32_t idx = 0; idx < 6; ++idx) {
        EZ_PROFILER_SCOPE("name", "%d", idx % 5);
    }
    inUse.profiler.collect();
    const auto& trees = inUse.profiler.getTracks()[0].trees;
    CTEST_ASSERT(trees.size() == 6U);
    CTEST_ASSERT(trees[2].zones[0].pLabel->name == "2");
    CTEST_ASSERT(trees[3].zones[0].pLabel->name == "(other names)");
    CTEST_ASSERT(trees[4].zones[0].pLabel == trees[3].zones[0].pLabel);
    CTEST_ASSERT(trees[5].zones[0].pLabel->name == "0");  // the known ones go on
    return true;
}

bool TestEzProfilerZones_EveryCallIsKept() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_FRAME("app", "frame");
        for (uint64_t idx = 1U; idx <= 3U; ++idx) {
            EZ_PROFILER_SCOPE("render", "pass");
            TestClock::advance(idx);
        }
    }
    inUse.profiler.collect();
    const auto& zones = inUse.profiler.getTracks()[0].trees[0].zones;
    CTEST_ASSERT(zones.size() == 4U);
    CTEST_ASSERT(zones[1].getDuration() == 1U);
    CTEST_ASSERT(zones[2].getDuration() == 2U);
    CTEST_ASSERT(zones[3].getDuration() == 3U);
    CTEST_ASSERT((zones[1].id != zones[2].id) && (zones[2].id != zones[3].id) && (zones[1].id != zones[3].id));
    return true;
}

bool TestEzProfilerZones_SameIdEachFrame() {
    TestProfilerInUse inUse;
    for (int32_t frameIdx = 0; frameIdx < 2; ++frameIdx) {
        EZ_PROFILER_FRAME("app", "frame");
        for (int32_t passIdx = 0; passIdx < 2; ++passIdx) {
            EZ_PROFILER_SCOPE("render", "pass");
            EZ_PROFILER_SCOPE("render", "draw");
        }
    }
    inUse.profiler.collect();
    const auto& trees = inUse.profiler.getTracks()[0].trees;
    CTEST_ASSERT(trees.size() == 2U);
    CTEST_ASSERT(trees[0].zones.size() == 5U);
    CTEST_ASSERT(trees[1].zones.size() == 5U);
    for (size_t zoneIdx = 0U; zoneIdx < 5U; ++zoneIdx) {
        CTEST_ASSERT(trees[0].zones[zoneIdx].id == trees[1].zones[zoneIdx].id);
    }
    CTEST_ASSERT(trees[0].zones[2].id != trees[0].zones[4].id);  // the same name under two parents
    return true;
}

bool TestEzProfilerZones_KeyTellsApart() {
    TestProfilerInUse inUse;
    const int32_t first = 0;
    const int32_t second = 0;
    const auto draw = [](const void* apKey) {
        EZ_PROFILER_SCOPE_KEY(apKey, "node", "shader");
    };
    {
        EZ_PROFILER_FRAME("app", "frame");
        draw(&first);
        draw(&second);
    }
    {
        EZ_PROFILER_FRAME("app", "frame");
        draw(&second);  // alone, it is still the second
    }
    inUse.profiler.collect();
    const auto& trees = inUse.profiler.getTracks()[0].trees;
    CTEST_ASSERT(trees[0].zones[1].pLabel == trees[0].zones[2].pLabel);
    CTEST_ASSERT(trees[0].zones[1].id != trees[0].zones[2].id);
    CTEST_ASSERT(trees[1].zones[1].id == trees[0].zones[2].id);
    return true;
}

bool TestEzProfilerZones_TwoInOneBlock() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_SCOPE("block", "first");
        TestClock::advance(1U);
        EZ_PROFILER_SCOPE("block", "second");
        TestClock::advance(1U);
    }
    inUse.profiler.collect();
    const auto& zones = inUse.profiler.getTracks()[0].trees[0].zones;
    CTEST_ASSERT(zones.size() == 2U);
    CTEST_ASSERT(zones[1].parent == 0U);
    CTEST_ASSERT(zones[1].depth == 1U);
    CTEST_ASSERT(zones[0].getDuration() == 2U);
    CTEST_ASSERT(zones[1].getDuration() == 1U);
    return true;
}

bool TestEzProfilerZones_StillRunning() {
    TestProfilerInUse inUse;
    {
        EZ_PROFILER_SCOPE("job", "long");
        {
            EZ_PROFILER_SCOPE("job", "step");
            TestClock::advance(4U);
        }
        inUse.profiler.collect();
        const auto& track = inUse.profiler.getTracks()[0];
        CTEST_ASSERT(track.trees.empty());
        CTEST_ASSERT(track.running.zones.size() == 2U);
        CTEST_ASSERT(track.running.zones[0].isRunning());
        CTEST_ASSERT(!track.running.zones[1].isRunning());
        CTEST_ASSERT(track.running.zones[1].getDuration() == 4U);
    }
    inUse.profiler.collect();
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT(track.running.zones.empty());
    CTEST_ASSERT(track.trees.size() == 1U);
    CTEST_ASSERT(track.trees[0].zones.size() == 2U);
    CTEST_ASSERT(track.trees[0].zones[0].getDuration() == 4U);
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzProfilerZones(const std::string& vTest) {
    IfTestExist(TestEzProfilerZones_Tree);
    else IfTestExist(TestEzProfilerZones_Labels);
    else IfTestExist(TestEzProfilerZones_LongName);
    else IfTestExist(TestEzProfilerZones_TooManyNames);
    else IfTestExist(TestEzProfilerZones_EveryCallIsKept);
    else IfTestExist(TestEzProfilerZones_SameIdEachFrame);
    else IfTestExist(TestEzProfilerZones_KeyTellsApart);
    else IfTestExist(TestEzProfilerZones_TwoInOneBlock);
    else IfTestExist(TestEzProfilerZones_StillRunning);
    return false;
}
