#include <TestEzProfilerGpu.h>

#include <testClock.h>
#include <testGpu.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezProfiler/gpu.hpp>

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

static const ez::profiler::Track* findTrack(const ez::profiler::Profiler& aProfiler, const std::string& aName) {
    for (const auto& track : aProfiler.getTracks()) {
        if (track.name == aName) {
            return &track;
        }
    }
    return nullptr;
}

// the zones of the gpu have the shape of the ones of a thread, on the clock of the cpu
bool TestEzProfilerGpu_LikeAThread() {
    TestProfilerInUse inUse;
    TestClock::advance(1000000U);
    TestGpuTrack gpu(inUse.profiler, "gpu", 500U);
    {
        EZ_PROFILER_GPU_SCOPE("render", "node %d", 4);
        {
            EZ_PROFILER_GPU_SCOPE("render", "pass");
        }
        {
            EZ_PROFILER_GPU_SCOPE("render", "pass");
        }
    }
    const auto written = TestClock::read();
    gpu.run(6U, 100U);
    EZ_PROFILER_GPU_RESOLVE();
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks().size() == 1U);
    const auto& track = inUse.profiler.getTracks()[0];
    CTEST_ASSERT((track.kind == ez::profiler::TrackKind_Gpu) && (track.name == "gpu") && track.alive);
    CTEST_ASSERT(track.trees.size() == 1U);
    const auto& zones = track.trees[0].zones;
    CTEST_ASSERT(zones.size() == 3U);
    CTEST_ASSERT((zones[0].pLabel->section == "render") && (zones[0].pLabel->name == "node 4"));
    CTEST_ASSERT((zones[0].begin == (written + 100U)) && (zones[0].getDuration() == 500U));
    CTEST_ASSERT((zones[1].depth == 1U) && (zones[1].begin == (written + 200U)) && (zones[1].getDuration() == 100U));
    CTEST_ASSERT((zones[2].depth == 1U) && (zones[2].begin == (written + 400U)) && (zones[2].id != zones[1].id));
    return true;
}

// the thread that writes for the gpu keeps its own track
bool TestEzProfilerGpu_OwnTrackBesideTheThread() {
    TestProfilerInUse inUse;
    TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
    EZ_PROFILER_THREAD("main");
    {
        EZ_PROFILER_SCOPE("app", "cpu side");
        EZ_PROFILER_GPU_SCOPE("app", "gpu side");
    }
    gpu.run(2U, 10U);
    gpu.resolve();
    inUse.profiler.collect();
    EZ_PROFILER_THREAD("");
    const auto* pThread = findTrack(inUse.profiler, "main");
    const auto* pGpu = findTrack(inUse.profiler, "gpu");
    CTEST_ASSERT((pThread != nullptr) && (pGpu != nullptr) && (inUse.profiler.getTracks().size() == 2U));
    CTEST_ASSERT((pThread->kind == ez::profiler::TrackKind_Thread) && (pThread->trees.size() == 1U));
    CTEST_ASSERT((pThread->trees[0].zones.size() == 1U) && (pThread->trees[0].zones[0].pLabel->name == "cpu side"));
    CTEST_ASSERT((pGpu->trees.size() == 1U) && (pGpu->trees[0].zones[0].pLabel->name == "gpu side"));
    return true;
}

static void writeFrame(TestGpuTrack& aoGpu) {
    EZ_PROFILER_FRAME("app", "frame");
    aoGpu.advance(10U);
    EZ_PROFILER_GPU_SCOPE("app", "gpu frame");
}

// the times come some frames later, join the frame that asked for them, and say meanwhile
// which frame is not whole
bool TestEzProfilerGpu_TimesComeLater() {
    TestProfilerInUse inUse;
    auto& profiler = inUse.profiler;
    TestGpuTrack gpu(profiler, "gpu", 0U);
    CTEST_ASSERT(profiler.getLastCompleteFrame() == 0U);
    for (int32_t idx = 0; idx < 3; ++idx) {
        writeFrame(gpu);
        gpu.resolve();
        profiler.collect();
    }
    CTEST_ASSERT(gpu.waitCount == 0U);
    CTEST_ASSERT(profiler.getFrames().size() == 3U);
    const auto* pTrack = findTrack(profiler, "gpu");
    CTEST_ASSERT(pTrack->trees.empty() && (pTrack->waitingFrame == 1U));
    CTEST_ASSERT(profiler.getLastCompleteFrame() == 0U);
    gpu.run(3U, 50U);  // the first frame, and the begin of the second
    gpu.resolve();
    profiler.collect();
    pTrack = findTrack(profiler, "gpu");
    CTEST_ASSERT((pTrack->trees.size() == 1U) && (pTrack->waitingFrame == 2U));
    CTEST_ASSERT(pTrack->getTreesOfFrame(1U).size() == 1U);
    CTEST_ASSERT(profiler.getLastCompleteFrame() == 1U);
    gpu.run(3U, 50U);
    gpu.resolve();
    profiler.collect();
    pTrack = findTrack(profiler, "gpu");
    CTEST_ASSERT((pTrack->trees.size() == 3U) && (pTrack->waitingFrame == 0U));
    CTEST_ASSERT(pTrack->getTreesOfFrame(3U).size() == 1U);
    CTEST_ASSERT(profiler.getLastCompleteFrame() == 3U);
    return true;
}

// a zone still open holds its frame, even when all its times so far are there
bool TestEzProfilerGpu_OpenZoneIsWaited() {
    TestProfilerInUse inUse;
    auto& profiler = inUse.profiler;
    TestGpuTrack gpu(profiler, "gpu", 0U);
    {
        ez::profiler::GpuScope scope;
        {
            EZ_PROFILER_FRAME("app", "frame");
            scope.begin(gpu, nullptr, "app", "across");
        }
        gpu.run(1U, 10U);
        gpu.resolve();
        profiler.collect();
        CTEST_ASSERT(findTrack(profiler, "gpu")->waitingFrame == 1U);
        CTEST_ASSERT(profiler.getLastCompleteFrame() == 0U);
    }
    gpu.run(1U, 10U);
    gpu.resolve();
    profiler.collect();
    CTEST_ASSERT(findTrack(profiler, "gpu")->waitingFrame == 0U);
    CTEST_ASSERT(profiler.getLastCompleteFrame() == 1U);
    return true;
}

// a context that never comes back does not hold the frames for ever
bool TestEzProfilerGpu_DelayIsBounded() {
    auto settings = TestClock::settings();
    settings.maxGpuDelay = 4U;
    TestProfilerInUse inUse(settings);
    TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
    for (uint64_t frame = 1U; frame <= 10U; ++frame) {
        writeFrame(gpu);
        inUse.profiler.collect();
        CTEST_ASSERT(inUse.profiler.getLastCompleteFrame() == ((frame > 4U) ? (frame - 4U) : 0U));
    }
    return true;
}

// without a timer left a zone is lost with what is inside, and counted ; the others stay whole
bool TestEzProfilerGpu_TimersRunOut() {
    auto settings = TestClock::settings();
    settings.gpuTimers = 8U;
    TestProfilerInUse inUse(settings);
    TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
    {
        EZ_PROFILER_GPU_SCOPE("app", "root");
        for (int32_t idx = 0; idx < 5; ++idx) {
            EZ_PROFILER_GPU_SCOPE("app", "child %d", idx);
            EZ_PROFILER_GPU_SCOPE("app", "inside");
        }
    }
    CTEST_ASSERT(gpu.timerCount <= 8U);
    gpu.run(8U, 10U);
    gpu.resolve();
    {
        EZ_PROFILER_GPU_SCOPE("app", "after");
    }
    gpu.run(2U, 10U);
    gpu.resolve();
    inUse.profiler.collect();
    const auto* pTrack = findTrack(inUse.profiler, "gpu");
    CTEST_ASSERT(pTrack->trees.size() == 2U);
    CTEST_ASSERT((pTrack->trees[0].zones.size() + pTrack->droppedZones) == 11U);
    CTEST_ASSERT((pTrack->droppedZones > 0U) && !pTrack->trees[0].zones[0].isRunning());
    CTEST_ASSERT(pTrack->trees[1].zones[0].pLabel->name == "after");
    return true;
}

// with no collect to make room, what is read waits : it is late, never lost
bool TestEzProfilerGpu_CollectComesLate() {
    auto settings = TestClock::settings();
    settings.eventsPerThread = 16U;
    TestProfilerInUse inUse(settings);
    TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
    for (int32_t idx = 0; idx < 40; ++idx) {
        EZ_PROFILER_GPU_SCOPE("app", "zone");
    }
    gpu.run(80U, 10U);
    for (int32_t idx = 0; idx < 6; ++idx) {
        gpu.resolve();
        gpu.resolve();
        inUse.profiler.collect();
    }
    const auto* pTrack = findTrack(inUse.profiler, "gpu");
    CTEST_ASSERT((pTrack->trees.size() == 40U) && (pTrack->droppedZones == 0U));
    for (const auto& tree : pTrack->trees) {
        CTEST_ASSERT(tree.zones[0].getDuration() == 10U);
    }
    return true;
}

// the two clocks drift : matched again after a while, and never in the middle of a tree
bool TestEzProfilerGpu_ClockShift() {
    auto settings = TestClock::settings();
    settings.gpuClockPeriod = 1U;
    TestProfilerInUse inUse(settings);
    TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
    {
        EZ_PROFILER_GPU_SCOPE("app", "first");
    }
    gpu.run(1U, 100U);
    gpu.resolve();
    TestClock::advance(700U);  // the gpu is late by 700 from now on
    gpu.advance(2000000U);     // the period is over, inside the tree
    gpu.run(1U, 100U);
    gpu.resolve();
    {
        EZ_PROFILER_GPU_SCOPE("app", "second");
    }
    const auto written = TestClock::read();
    gpu.run(2U, 100U);
    gpu.resolve();
    inUse.profiler.collect();
    const auto* pTrack = findTrack(inUse.profiler, "gpu");
    CTEST_ASSERT(pTrack->trees.size() == 2U);
    CTEST_ASSERT(pTrack->trees[0].zones[0].getDuration() == 2000100U);  // its own clock alone
    CTEST_ASSERT(pTrack->trees[1].zones[0].begin == (written + 100U));
    CTEST_ASSERT(pTrack->trees[1].zones[0].getDuration() == 100U);
    return true;
}

// the clock of the gpu goes back to zero : the zone in between is lost, the next ones are right
bool TestEzProfilerGpu_ClockFromZero() {
    TestProfilerInUse inUse;
    TestClock::advance(1000000U);
    TestGpuTrack gpu(inUse.profiler, "gpu", 60ULL * 1000000000ULL);
    {
        EZ_PROFILER_GPU_SCOPE("app", "before");
    }
    gpu.run(2U, 100U);
    gpu.resolve();
    {
        EZ_PROFILER_GPU_SCOPE("app", "across");
    }
    gpu.run(1U, 100U);
    gpu.resolve();
    gpu.clock = 0U;
    gpu.run(1U, 100U);
    gpu.resolve();
    {
        EZ_PROFILER_GPU_SCOPE("app", "after");
    }
    const auto written = TestClock::read();
    gpu.run(2U, 100U);
    gpu.resolve();
    inUse.profiler.collect();
    const auto* pTrack = findTrack(inUse.profiler, "gpu");
    CTEST_ASSERT(pTrack->trees.size() == 3U);
    CTEST_ASSERT(pTrack->trees[1].zones[0].getDuration() == 0U);
    CTEST_ASSERT(pTrack->trees[2].zones[0].begin == (written + 100U));
    CTEST_ASSERT(pTrack->trees[2].zones[0].getDuration() == 100U);
    return true;
}

// nothing is asked to a context that is not the current one : its zone ends with the last
// thing it measured
bool TestEzProfilerGpu_OtherContextCurrent() {
    TestProfilerInUse inUse;
    TestGpuTrack first(inUse.profiler, "first", 0U);
    TestGpuTrack second(inUse.profiler, "second", 0U);
    ez::profiler::GpuTrack::setCurrent(&first);
    {
        EZ_PROFILER_GPU_SCOPE("app", "root");
        {
            EZ_PROFILER_GPU_SCOPE("app", "child");
        }
        ez::profiler::GpuTrack::setCurrent(&second);
        EZ_PROFILER_GPU_SCOPE("app", "of the second");
    }
    CTEST_ASSERT((first.timerCount == 3U) && (second.timerCount == 2U));
    second.run(2U, 10U);
    first.run(3U, 10U);
    first.resolve();  // not the current one : it reads nothing
    inUse.profiler.collect();
    CTEST_ASSERT(findTrack(inUse.profiler, "first")->running.zones.empty());
    second.resolve();
    ez::profiler::GpuTrack::setCurrent(&first);
    first.resolve();
    inUse.profiler.collect();
    const auto* pFirst = findTrack(inUse.profiler, "first");
    CTEST_ASSERT(pFirst->trees.size() == 1U);
    const auto& zones = pFirst->trees[0].zones;
    CTEST_ASSERT((zones.size() == 2U) && (zones[0].end == zones[1].end));
    CTEST_ASSERT(findTrack(inUse.profiler, "second")->trees.size() == 1U);
    ez::profiler::GpuTrack::setCurrent(nullptr);
    {
        EZ_PROFILER_GPU_SCOPE("app", "nowhere");
    }
    CTEST_ASSERT((first.timerCount == 3U) && (second.timerCount == 2U));
    return true;
}

// a context whose thread stops coming waits for its last times
bool TestEzProfilerGpu_WorkerGoesToSleep() {
    TestProfilerInUse inUse;
    TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
    writeFrame(gpu);
    gpu.resolve();
    CTEST_ASSERT(gpu.waitCount == 0U);
    gpu.finish();
    CTEST_ASSERT(gpu.waitCount == 2U);
    inUse.profiler.collect();
    CTEST_ASSERT(findTrack(inUse.profiler, "gpu")->trees.size() == 1U);
    CTEST_ASSERT(inUse.profiler.getLastCompleteFrame() == 1U);
    return true;
}

// a pause does not lose the times still to come
bool TestEzProfilerGpu_PauseThenResolve() {
    TestProfilerInUse inUse;
    TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
    writeFrame(gpu);
    inUse.profiler.setPaused(true);
    writeFrame(gpu);
    CTEST_ASSERT(gpu.timerCount == 2U);
    gpu.run(2U, 10U);
    EZ_PROFILER_GPU_RESOLVE();
    inUse.profiler.collect();
    CTEST_ASSERT(findTrack(inUse.profiler, "gpu")->trees.size() == 1U);
    CTEST_ASSERT(inUse.profiler.getLastCompleteFrame() == 1U);
    return true;
}

bool TestEzProfilerGpu_OffLooksAtNothing() {
    TestProfilerInUse inUse;
    TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
    inUse.profiler.setActive(false);
    int32_t callCount = 0;
    {
        EZ_PROFILER_GPU_SCOPE("app", "zone %d", ++callCount);
        EZ_PROFILER_GPU_SCOPE_KEY(&gpu, "app", "zone %d", ++callCount);
        ez::profiler::GpuScope written;  // without the macros
        written.begin(gpu, nullptr, "app", "zone");
    }
    CTEST_ASSERT((callCount == 0) && (gpu.timerCount == 0U));
    return true;
}

// the past of a context stays once it is gone, and waits for nothing
bool TestEzProfilerGpu_EndedContextStays() {
    TestProfilerInUse inUse;
    {
        TestGpuTrack gpu(inUse.profiler, "gpu", 0U);
        writeFrame(gpu);
    }
    CTEST_ASSERT(ez::profiler::GpuTrack::getCurrent() == nullptr);
    inUse.profiler.collect();
    const auto* pTrack = findTrack(inUse.profiler, "gpu");
    CTEST_ASSERT((pTrack != nullptr) && !pTrack->alive && (pTrack->waitingFrame == 0U));
    CTEST_ASSERT((pTrack->trees.size() == 1U) && (pTrack->trees[0].zones[0].pLabel->name == "gpu frame"));
    return true;
}

bool TestEzProfilerGpu_ProfilerGoesFirst() {
    std::unique_ptr<ez::profiler::Profiler> pProfiler(new ez::profiler::Profiler(TestClock::settings()));
    pProfiler->setActive(true);
    TestGpuTrack gpu(*pProfiler, "gpu", 0U);
    {
        EZ_PROFILER_GPU_SCOPE("app", "zone");
    }
    CTEST_ASSERT(gpu.timerCount == 2U);
    pProfiler.reset();
    {
        EZ_PROFILER_GPU_SCOPE("app", "zone");
    }
    CTEST_ASSERT(gpu.timerCount == 2U);
    gpu.run(2U, 10U);
    gpu.resolve();
    return true;
}

// each thread has its context, all are read while they write
bool TestEzProfilerGpu_ContextsOnThreads() {
    ez::profiler::Settings settings;
    settings.maxFrames = 1U << 20U;  // nothing is forgotten
    TestProfilerInUse inUse(settings);
    auto& profiler = inUse.profiler;
    constexpr size_t threadCount = 3U;
    constexpr size_t jobCount = 400U;
    std::atomic<size_t> overCount{0U};
    std::vector<std::thread> threads;
    for (size_t threadIdx = 0U; threadIdx < threadCount; ++threadIdx) {
        threads.emplace_back([&profiler, &overCount, threadIdx]() {
            {
                TestGpuTrack gpu(profiler, "gpu " + std::to_string(threadIdx), 7000U * threadIdx);
                for (size_t jobIdx = 0U; jobIdx < jobCount; ++jobIdx) {
                    {
                        EZ_PROFILER_GPU_SCOPE("job", "job %u", static_cast<uint32_t>(jobIdx % 10U));
                        EZ_PROFILER_GPU_SCOPE("job", "inside");
                    }
                    gpu.run(3U, 10U);
                    gpu.resolve();
                }
            }
            ++overCount;
        });
    }
    while (overCount.load() < threadCount) {
        {
            EZ_PROFILER_FRAME("app", "frame");
        }
        profiler.collect();
        profiler.getLastCompleteFrame();
        std::this_thread::yield();
    }
    for (auto& thread : threads) {
        thread.join();
    }
    profiler.collect();
    size_t gpuTrackCount = 0U;
    for (const auto& track : profiler.getTracks()) {
        if (track.kind != ez::profiler::TrackKind_Gpu) {
            continue;
        }
        ++gpuTrackCount;
        CTEST_ASSERT((track.droppedZones == 0U) && !track.alive && (track.trees.size() == jobCount));
        for (const auto& tree : track.trees) {
            CTEST_ASSERT((tree.zones.size() == 2U) && !tree.zones[0].isRunning());
            CTEST_ASSERT((tree.zones[1].begin >= tree.zones[0].begin) && (tree.zones[1].end <= tree.zones[0].end));
        }
    }
    CTEST_ASSERT(gpuTrackCount == threadCount);
    return true;
}

bool TestEzProfilerGpu(const std::string& vTest) {
    IfTestExist(TestEzProfilerGpu_LikeAThread);
    else IfTestExist(TestEzProfilerGpu_OwnTrackBesideTheThread);
    else IfTestExist(TestEzProfilerGpu_TimesComeLater);
    else IfTestExist(TestEzProfilerGpu_OpenZoneIsWaited);
    else IfTestExist(TestEzProfilerGpu_DelayIsBounded);
    else IfTestExist(TestEzProfilerGpu_TimersRunOut);
    else IfTestExist(TestEzProfilerGpu_CollectComesLate);
    else IfTestExist(TestEzProfilerGpu_ClockShift);
    else IfTestExist(TestEzProfilerGpu_ClockFromZero);
    else IfTestExist(TestEzProfilerGpu_OtherContextCurrent);
    else IfTestExist(TestEzProfilerGpu_WorkerGoesToSleep);
    else IfTestExist(TestEzProfilerGpu_PauseThenResolve);
    else IfTestExist(TestEzProfilerGpu_OffLooksAtNothing);
    else IfTestExist(TestEzProfilerGpu_EndedContextStays);
    else IfTestExist(TestEzProfilerGpu_ProfilerGoesFirst);
    else IfTestExist(TestEzProfilerGpu_ContextsOnThreads);
    return false;
}
