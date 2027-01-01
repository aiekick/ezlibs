#include <TestEzProfilerFrames.h>
#include <TestEzProfilerGpu.h>
#include <TestEzProfilerLimits.h>
#include <TestEzProfilerSwitch.h>
#include <TestEzProfilerThreads.h>
#include <TestEzProfilerVulkan.h>
#include <TestEzProfilerZones.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezLog.hpp>
#include <ezlibs/ezProfiler/ezProfiler.hpp>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>

bool TestProfiler(const std::string& vTest) {
    IfTestCollectionExist(TestEzProfilerFrames);
    else IfTestCollectionExist(TestEzProfilerGpu);
    else IfTestCollectionExist(TestEzProfilerLimits);
    else IfTestCollectionExist(TestEzProfilerSwitch);
    else IfTestCollectionExist(TestEzProfilerThreads);
    else IfTestCollectionExist(TestEzProfilerVulkan);
    else IfTestCollectionExist(TestEzProfilerZones);
    return false;
}

////////////////////////////////////////////////////////////////////////////
//// COST MODE : what one zone costs, by hand (EzLibs_TestProfiler cost)
////////////////////////////////////////////////////////////////////////////

static double costOfZone(ez::profiler::Profiler& aoProfiler, bool aFormatted) {
    const uint32_t frameCount = 500U;
    const uint32_t zoneCount = 2000U;
    uint64_t spent = 0U;
    for (uint32_t frameIdx = 0U; frameIdx < frameCount; ++frameIdx) {
        const auto start = std::chrono::steady_clock::now();
        {
            EZ_PROFILER_FRAME("cost", "frame");
            for (uint32_t zoneIdx = 0U; zoneIdx < zoneCount; ++zoneIdx) {
                if (aFormatted) {
                    EZ_PROFILER_SCOPE("cost", "zone %u", zoneIdx & 63U);
                } else {
                    EZ_PROFILER_SCOPE("cost", "zone");
                }
            }
        }
        spent += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count());
        aoProfiler.collect();
    }
    return static_cast<double>(spent) / (static_cast<double>(frameCount) * zoneCount);
}

static int cost() {
    auto& profiler = ez::profiler::Profiler::ref();
    printf("off             : %.2f ns per zone\n", costOfZone(profiler, false));
    profiler.setActive(true);
    printf("on              : %.2f ns per zone\n", costOfZone(profiler, false));
    printf("on, name made   : %.2f ns per zone\n", costOfZone(profiler, true));
    const auto start = std::chrono::steady_clock::now();
    costOfZone(profiler, false);
    const auto spent = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    printf("with its collect: %.2f ns per zone\n", (spent * 1e6) / (500.0 * 2000.0));
    return 0;
}

int main(int argc, char** argv) {
    ez::Log::initSingleton();
    if ((argc > 1) && (std::string(argv[1]) == "cost")) {
        return cost();
    }
    if (argc > 1) {
        printf("Exec test : %s\n", argv[1]);
        return TestProfiler(argv[1]) ? 0 : 1;
    }
    // User testing
    return TestProfiler("TestEzProfilerZones_Tree") ? 0 : 1;
}
