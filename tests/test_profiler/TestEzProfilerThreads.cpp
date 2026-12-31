#include <TestEzProfilerThreads.h>

#include <testClock.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezProfiler/ezProfiler.hpp>

#include <atomic>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

// every tree is whole : a parent holds its children in time, and each says its place
static bool isWhole(const ez::profiler::Tree& aTree) {
    const auto& zones = aTree.zones;
    for (size_t idx = 0U; idx < zones.size(); ++idx) {
        const auto& zone = zones[idx];
        const auto& parent = zones[zone.parent];
        if (zone.isRunning() || (zone.next <= idx) || (zone.next > zones.size()) || (zone.end < zone.begin)) {
            return false;
        }
        if ((idx > 0U) && ((zone.parent >= idx) || (zone.depth != (parent.depth + 1U)) || (zone.next > parent.next))) {
            return false;
        }
        if ((zone.begin < parent.begin) || (zone.end > parent.end)) {
            return false;
        }
    }
    return !zones.empty() && (zones[0].next == zones.size());
}

bool TestEzProfilerThreads_OneTrackEach() {
    TestProfilerInUse inUse((ez::profiler::Settings()));
    {
        EZ_PROFILER_FRAME("app", "frame");
        std::vector<std::thread> threads;
        for (int32_t threadIdx = 0; threadIdx < 4; ++threadIdx) {
            threads.emplace_back([threadIdx]() {
                EZ_PROFILER_THREAD("worker " + std::to_string(threadIdx));
                for (int32_t idx = 0; idx < 50; ++idx) {
                    EZ_PROFILER_SCOPE("job", "job %d of %d", idx, threadIdx);
                    EZ_PROFILER_SCOPE("job", "inside");
                }
                {
                    EZ_PROFILER_FRAME("app", "frame");  // the main thread has its own open : a zone
                }
            });
        }
        for (auto& thread : threads) {
            thread.join();
        }
    }
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getFrames().size() == 1U);
    CTEST_ASSERT(inUse.profiler.getTracks().size() == 5U);
    std::set<std::string> names;
    for (const auto& track : inUse.profiler.getTracks()) {
        names.insert(track.name);
        CTEST_ASSERT(track.droppedZones == 0U);
        for (const auto& tree : track.trees) {
            CTEST_ASSERT(isWhole(tree));
            CTEST_ASSERT(tree.frame == 1U);
        }
        if (track.id != inUse.profiler.getFrames()[0].trackId) {
            CTEST_ASSERT(!track.alive);
            CTEST_ASSERT(track.trees.size() == 51U);
            CTEST_ASSERT(track.trees[7].zones.size() == 2U);
            CTEST_ASSERT(track.trees[7].zones[0].pLabel->name == ("job 7 of " + track.name.substr(7U)));
        } else {
            CTEST_ASSERT(track.alive);
        }
    }
    CTEST_ASSERT((names.count("worker 0") + names.count("worker 1") + names.count("worker 2") + names.count("worker 3")) == 4U);
    return true;
}

bool TestEzProfilerThreads_EndedThreadStays() {
    auto settings = TestClock::settings();
    settings.maxFrames = 3U;
    TestProfilerInUse inUse(settings);
    const auto runFrame = []() {
        {
            EZ_PROFILER_FRAME("app", "frame");
            TestClock::advance(10U);
        }
        TestClock::advance(1U);
    };
    runFrame();
    std::thread worker([]() {
        EZ_PROFILER_THREAD("short");
        EZ_PROFILER_SCOPE("job", "job");
        TestClock::advance(5U);
    });
    worker.join();
    runFrame();
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks().size() == 2U);
    CTEST_ASSERT(inUse.profiler.getTracks()[1].name == "short");
    CTEST_ASSERT(!inUse.profiler.getTracks()[1].alive);
    runFrame();
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks().size() == 2U);  // its job is still in the past shown
    CTEST_ASSERT(inUse.profiler.getTracks()[1].trees[0].zones[0].pLabel->name == "job");
    runFrame();
    runFrame();
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks().size() == 1U);
    return true;
}

bool TestEzProfilerThreads_ManyShortThreads() {
    ez::profiler::Settings settings;
    settings.maxEndedTracks = 4U;
    TestProfilerInUse inUse(settings);
    for (int32_t idx = 0; idx < 60; ++idx) {
        std::thread([idx]() {
            EZ_PROFILER_THREAD("short " + std::to_string(idx));
            EZ_PROFILER_SCOPE("job", "job");
        }).join();
        inUse.profiler.collect();
        CTEST_ASSERT(inUse.profiler.getTracks().size() <= 4U);
    }
    CTEST_ASSERT(inUse.profiler.getTracks().size() == 4U);
    CTEST_ASSERT(inUse.profiler.getTracks().front().name == "short 56");  // the last ones
    CTEST_ASSERT(inUse.profiler.getTracks().back().name == "short 59");
    return true;
}

bool TestEzProfilerThreads_CollectWhileWriting() {
    ez::profiler::Settings settings;
    settings.eventsPerThread = 256U;  // small : the ring turns, and is full at times
    settings.maxZonesPerTrack = 1U << 20U;
    settings.maxFrames = 1U << 20U;
    TestProfilerInUse inUse(settings);
    const uint32_t threadCount = 3U;
    const uint32_t rootCount = 4000U;
    std::atomic<uint32_t> doneCount{0U};
    std::vector<std::thread> threads;
    for (uint32_t threadIdx = 0U; threadIdx < threadCount; ++threadIdx) {
        threads.emplace_back([&doneCount]() {
            for (uint32_t idx = 0U; idx < rootCount; ++idx) {
                EZ_PROFILER_SCOPE("root", "root %u", idx % 300U);
                for (uint32_t childIdx = 0U; childIdx < 3U; ++childIdx) {
                    EZ_PROFILER_SCOPE("child", "child %u", childIdx);
                    EZ_PROFILER_SCOPE("leaf", "leaf");
                }
            }
            ++doneCount;
        });
    }
    while (doneCount.load() < threadCount) {
        inUse.profiler.collect();
        for (const auto& track : inUse.profiler.getTracks()) {
            if (!track.trees.empty()) {
                CTEST_ASSERT(isWhole(track.trees.back()));
            }
        }
    }
    for (auto& thread : threads) {
        thread.join();
    }
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks().size() == threadCount);
    for (const auto& track : inUse.profiler.getTracks()) {
        for (const auto& tree : track.trees) {
            CTEST_ASSERT(isWhole(tree));
            CTEST_ASSERT(tree.zones[0].depth == 0U);
        }
        // nothing vanished in silence
        CTEST_ASSERT((track.zoneCount + track.droppedZones) == (static_cast<uint64_t>(rootCount) * 7U));
    }
    return true;
}

bool TestEzProfilerThreads_SwitchWhileWriting() {
    TestProfilerInUse inUse((ez::profiler::Settings()));
    std::atomic<bool> stop{false};
    std::thread frames([&stop]() {
        while (!stop.load()) {
            EZ_PROFILER_FRAME("app", "frame");
            for (int32_t idx = 0; idx < 5; ++idx) {
                EZ_PROFILER_SCOPE("render", "pass %d", idx);
            }
        }
    });
    std::thread worker([&stop]() {
        while (!stop.load()) {
            EZ_PROFILER_SCOPE("job", "job");
            EZ_PROFILER_SCOPE("job", "inside");
        }
    });
    bool whole = true;
    for (int32_t idx = 0; idx < 2000; ++idx) {
        inUse.profiler.setPaused((idx % 2) == 0);
        inUse.profiler.collect();
        for (const auto& track : inUse.profiler.getTracks()) {
            for (const auto& tree : track.trees) {
                if (tree.zones[0].pLabel->name == "frame") {
                    // a frame shown is a whole one, unless the ring was full
                    whole = whole && ((tree.zones.size() == 6U) || (track.droppedZones > 0U));
                }
            }
        }
        if ((idx % 50) == 0) {
            inUse.profiler.clear();
        }
    }
    stop.store(true);
    frames.join();
    worker.join();
    inUse.profiler.setPaused(false);
    CTEST_ASSERT(inUse.profiler.isRecording());
    CTEST_ASSERT(whole);
    return true;
}

bool TestEzProfilerThreads_TwoProfilers() {
    ez::profiler::Profiler first(TestClock::settings());
    ez::profiler::Profiler second(TestClock::settings());
    first.setActive(true);
    second.setActive(true);
    EZ_PROFILER_THREAD("both");
    for (int32_t idx = 0; idx < 3; ++idx) {
        ez::profiler::Profiler::setCurrent(&first);
        {
            EZ_PROFILER_SCOPE("app", "of the first");
        }
        ez::profiler::Profiler::setCurrent(&second);
        {
            EZ_PROFILER_SCOPE("app", "of the second");
        }
    }
    ez::profiler::Profiler::setCurrent(nullptr);
    first.collect();
    second.collect();
    CTEST_ASSERT((first.getTracks().size() == 1U) && (second.getTracks().size() == 1U));
    CTEST_ASSERT((first.getTracks()[0].trees.size() == 3U) && (second.getTracks()[0].trees.size() == 3U));
    CTEST_ASSERT(first.getTracks()[0].trees[2].zones[0].pLabel->name == "of the first");
    CTEST_ASSERT(second.getTracks()[0].trees[2].zones[0].pLabel->name == "of the second");
    CTEST_ASSERT((first.getTracks()[0].name == "both") && (second.getTracks()[0].name == "both"));
    return true;
}

bool TestEzProfilerThreads_LabelsOutliveTheProfiler() {
    ez::profiler::Track kept;
    std::thread([&kept]() {
        TestProfilerInUse inUse;
        {
            EZ_PROFILER_SCOPE("app", "a name long enough to be on the heap %d", 7);
        }
        inUse.profiler.collect();
        kept = inUse.profiler.getTracks()[0];
    }).join();
    CTEST_ASSERT(kept.trees[0].zones[0].pLabel->name == "a name long enough to be on the heap 7");
    // a profiler that is gone leaves the macros without one
    CTEST_ASSERT(ez::profiler::Profiler::getRecording() == nullptr);
    {
        EZ_PROFILER_SCOPE("app", "nobody");
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzProfilerThreads(const std::string& vTest) {
    IfTestExist(TestEzProfilerThreads_OneTrackEach);
    else IfTestExist(TestEzProfilerThreads_EndedThreadStays);
    else IfTestExist(TestEzProfilerThreads_ManyShortThreads);
    else IfTestExist(TestEzProfilerThreads_CollectWhileWriting);
    else IfTestExist(TestEzProfilerThreads_SwitchWhileWriting);
    else IfTestExist(TestEzProfilerThreads_TwoProfilers);
    else IfTestExist(TestEzProfilerThreads_LabelsOutliveTheProfiler);
    return false;
}
