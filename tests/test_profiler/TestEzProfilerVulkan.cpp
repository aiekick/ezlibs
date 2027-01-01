#include <TestEzProfilerVulkan.h>

#include <testClock.h>
#include <testVulkan.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezProfiler/vulkan.hpp>

#include <chrono>
#include <memory>
#include <string>

// a vulkan as new for the time of a test, and its track
class TestVulkanInUse {
public:
    TestProfilerInUse inUse;
    TestVulkan::CommandBuffer commands;
    std::unique_ptr<ez::profiler::VkTrack> pTrack;

public:
    explicit TestVulkanInUse(const ez::profiler::Settings& aSettings = TestClock::settings(), uint32_t aValidBits = 64U, uint64_t aTicks = 0U)
        : inUse(aSettings) {
        TestVulkan::state() = TestVulkan::State();
        TestVulkan::state().validBits = aValidBits;
        TestVulkan::state().ticks = aTicks;
        pTrack = ez::profiler::VkTrack::create("queue", TestVulkan::info(), &TestVulkan::load, inUse.profiler);
        if (pTrack != nullptr) {
            pTrack->setCommandBuffer(&commands);
        }
    }
    const ez::profiler::Track& read() {
        EZ_PROFILER_GPU_RESOLVE();
        inUse.profiler.collect();
        return inUse.profiler.getTracks()[0];
    }
};

// the ticks of the queue are nanoseconds on the clock of the cpu
bool TestEzProfilerVulkan_Times() {
    TestVulkanInUse vulkan(TestClock::settings(), 64U, 7000000000000ULL);
    CTEST_ASSERT(vulkan.pTrack != nullptr);
    {
        EZ_PROFILER_GPU_SCOPE("render", "node");
        EZ_PROFILER_GPU_SCOPE("render", "pass");
    }
    const auto written = TestClock::read();
    TestVulkan::submit(vulkan.commands, 100U);
    const auto& track = vulkan.read();
    CTEST_ASSERT((track.kind == ez::profiler::TrackKind_Gpu) && (track.name == "queue") && (track.trees.size() == 1U));
    const auto& zones = track.trees[0].zones;
    CTEST_ASSERT(zones.size() == 2U);
    CTEST_ASSERT((zones[0].begin == (written + 250U)) && (zones[0].getDuration() == 750U));
    CTEST_ASSERT((zones[1].begin == (written + 500U)) && (zones[1].getDuration() == 250U));
    CTEST_ASSERT(TestVulkan::state().misuseCount == 0U);
    return true;
}

// what was not sent is not read, and never as the time of a zone before it
bool TestEzProfilerVulkan_NotSentYet() {
    auto settings = TestClock::settings();
    settings.gpuTimers = 4U;
    TestVulkanInUse vulkan(settings);
    for (int32_t idx = 0; idx < 5; ++idx) {  // the timers are used again
        {
            EZ_PROFILER_GPU_SCOPE("app", "zone");
        }
        CTEST_ASSERT(vulkan.read().trees.size() == static_cast<size_t>(idx));
        TestVulkan::submit(vulkan.commands, 100U);
        const auto& track = vulkan.read();
        CTEST_ASSERT(track.trees.size() == static_cast<size_t>(idx + 1));
        CTEST_ASSERT(track.trees.back().zones[0].getDuration() == 250U);
    }
    CTEST_ASSERT(TestVulkan::state().misuseCount == 0U);
    return true;
}

// commands that are never sent do not hold the app : their times are lost, the next ones are right
bool TestEzProfilerVulkan_NeverSent() {
    auto settings = TestClock::settings();
    settings.maxGpuWait = 5U;
    TestVulkanInUse vulkan(settings);
    {
        EZ_PROFILER_GPU_SCOPE("app", "sent");
    }
    TestVulkan::submit(vulkan.commands, 100U);
    for (int32_t idx = 0; idx < 20; ++idx) {
        EZ_PROFILER_GPU_SCOPE("app", "lost");
    }
    vulkan.commands.queries.clear();
    const auto start = std::chrono::steady_clock::now();
    vulkan.pTrack->finish();
    CTEST_ASSERT((std::chrono::steady_clock::now() - start) >= std::chrono::milliseconds(5));
    vulkan.inUse.profiler.collect();
    CTEST_ASSERT(vulkan.inUse.profiler.getTracks()[0].waitingFrame == 0U);
    {
        EZ_PROFILER_GPU_SCOPE("app", "after");
    }
    const auto written = TestClock::read();
    TestVulkan::submit(vulkan.commands, 100U);
    const auto& track = vulkan.read();
    CTEST_ASSERT(track.trees.size() == 22U);
    CTEST_ASSERT(track.trees[1].zones[0].getDuration() == 0U);
    CTEST_ASSERT((track.trees[21].zones[0].begin == (written + 250U)) && (track.trees[21].zones[0].getDuration() == 250U));
    return true;
}

// a counter of 36 bits starts again from zero in the middle of a zone : nothing is seen of it
bool TestEzProfilerVulkan_CounterTurns() {
    TestVulkanInUse vulkan(TestClock::settings(), 36U, (1ULL << 36U) - 150U);
    {
        EZ_PROFILER_GPU_SCOPE("app", "across");
    }
    const auto written = TestClock::read();
    TestVulkan::submit(vulkan.commands, 100U);
    const auto& track = vulkan.read();
    CTEST_ASSERT(track.trees.size() == 1U);
    CTEST_ASSERT(track.trees[0].zones[0].begin == (written + 250U));
    CTEST_ASSERT(track.trees[0].zones[0].getDuration() == 250U);
    return true;
}

// a zone goes from a command buffer to the next one, and is nothing without one
bool TestEzProfilerVulkan_CommandBuffers() {
    TestVulkanInUse vulkan;
    TestVulkan::CommandBuffer next;
    {
        EZ_PROFILER_GPU_SCOPE("app", "across");
        vulkan.pTrack->setCommandBuffer(&next);
    }
    CTEST_ASSERT((vulkan.commands.queries.size() == 1U) && (next.queries.size() == 1U));
    vulkan.pTrack->setCommandBuffer(nullptr);
    int32_t callCount = 0;
    {
        EZ_PROFILER_GPU_SCOPE("app", "nowhere %d", ++callCount);
    }
    CTEST_ASSERT(callCount == 0);
    vulkan.pTrack->setCommandBuffer(&next);
    {
        EZ_PROFILER_GPU_SCOPE("app", "cut");
        vulkan.pTrack->setCommandBuffer(nullptr);
    }
    TestVulkan::submit(vulkan.commands, 100U);
    TestVulkan::submit(next, 100U);
    const auto& track = vulkan.read();
    CTEST_ASSERT(track.trees.size() == 2U);
    CTEST_ASSERT(track.trees[0].zones[0].getDuration() == 250U);
    CTEST_ASSERT(!track.trees[1].zones[0].isRunning() && (track.trees[1].zones[0].getDuration() == 0U));
    return true;
}

// a queue or a device that can not be measured says what it lacks, the names of the extensions are as good
bool TestEzProfilerVulkan_Refused() {
    TestProfilerInUse inUse;
    TestVulkan::state() = TestVulkan::State();
    auto& missing = TestVulkan::state().missing;
    std::string error;
    const auto create = [&inUse, &error](const ez::profiler::VkTrackInfo& aInfo) {
        error.clear();
        return ez::profiler::VkTrack::create("queue", aInfo, &TestVulkan::load, inUse.profiler, &error);
    };
    auto info = TestVulkan::info();
    info.timestampValidBits = 0U;
    CTEST_ASSERT((create(info) == nullptr) && (error == "this queue has no timestamp"));
    info = TestVulkan::info();
    info.timestampPeriod = 0.0f;
    CTEST_ASSERT((create(info) == nullptr) && (error == "this queue has no timestamp"));
    info = TestVulkan::info();
    missing = {"vkCmdWriteTimestamp"};
    CTEST_ASSERT((create(info) == nullptr) && (error == "no vkCmdWriteTimestamp"));
    missing = {"vkResetQueryPool"};
    CTEST_ASSERT(create(info) != nullptr);
    missing = {"vkResetQueryPool", "vkResetQueryPoolEXT"};
    CTEST_ASSERT((create(info) == nullptr) && (error.find("hostQueryReset") != std::string::npos));
    missing = {"vkGetCalibratedTimestampsKHR"};
    CTEST_ASSERT(create(info) != nullptr);
    missing = {"vkGetCalibratedTimestampsKHR", "vkGetCalibratedTimestampsEXT"};
    CTEST_ASSERT((create(info) == nullptr) && (error.find("VK_KHR_calibrated_timestamps") != std::string::npos));
    missing.clear();
    TestVulkan::state().poolRefused = true;
    CTEST_ASSERT((create(info) == nullptr) && (error == "the query pool is refused"));
    CTEST_ASSERT(ez::profiler::GpuTrack::getCurrent() == nullptr);
    CTEST_ASSERT(TestVulkan::state().poolCount == 0U);
    return true;
}

// the last times are read, and the timers go with the track, current or not
bool TestEzProfilerVulkan_End() {
    {
        TestVulkanInUse vulkan;
        {
            EZ_PROFILER_GPU_SCOPE("app", "last");
        }
        TestVulkan::submit(vulkan.commands, 100U);
        vulkan.pTrack.reset();
        CTEST_ASSERT(TestVulkan::state().poolCount == 0U);
        vulkan.inUse.profiler.collect();
        CTEST_ASSERT(vulkan.inUse.profiler.getTracks()[0].trees.size() == 1U);
    }
    TestVulkanInUse vulkan;
    ez::profiler::GpuTrack::setCurrent(nullptr);
    vulkan.pTrack.reset();
    CTEST_ASSERT(TestVulkan::state().poolCount == 0U);
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzProfilerVulkan(const std::string& vTest) {
    IfTestExist(TestEzProfilerVulkan_Times);
    else IfTestExist(TestEzProfilerVulkan_NotSentYet);
    else IfTestExist(TestEzProfilerVulkan_NeverSent);
    else IfTestExist(TestEzProfilerVulkan_CounterTurns);
    else IfTestExist(TestEzProfilerVulkan_CommandBuffers);
    else IfTestExist(TestEzProfilerVulkan_Refused);
    else IfTestExist(TestEzProfilerVulkan_End);
    return false;
}
