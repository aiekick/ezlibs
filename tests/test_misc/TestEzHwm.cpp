#include <TestEzHwm.h>
#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezHwm.hpp>

#include <chrono>
#include <cmath>
#include <vector>

namespace {

// keeps this process on the cpu for a while so the sampler has something
// real to measure. the accumulator is observed at the end so the optimizer
// cannot elide the loop
void burnCpu(int64_t aDurationMs) {
    const auto startTime = std::chrono::steady_clock::now();
    double accumulator = 0.0;
    uint64_t iterationIndex = 0;
    while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startTime).count() < aDurationMs) {
        accumulator += std::sin(static_cast<double>(iterationIndex) * 0.001);
        ++iterationIndex;
    }
    volatile double observableSink = accumulator;
    (void)observableSink;
}

}  // namespace

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

// create() inits the sampler and returns null when the platform counters
// refuse : a non-null sampler measures straight away. before that contract,
// create() handed back an UNinitialized sampler whose sample() returned
// early, and every caller that trusted it read 0% forever
bool TestEzHwm_CreateReturnsInitializedSampler() {
    ez::hwm::Sampler::SamplerPtr sampler = ez::hwm::Sampler::create();
    CTEST_ASSERT(sampler != nullptr);
    sampler->setMinSampleIntervalMs(0);  // no throttle : every sample() recomputes
    burnCpu(400);
    sampler->sample();
    CTEST_ASSERT_MESSAGE(sampler->getCpuUsagePercent() > 0.0, "the sampler measured nothing : create() did not init it");
    return true;
}

// whatever the platform reports, the served percents stay a percentage
bool TestEzHwm_PercentsStayInRange() {
    ez::hwm::Sampler::SamplerPtr sampler = ez::hwm::Sampler::create();
    CTEST_ASSERT(sampler != nullptr);
    sampler->setMinSampleIntervalMs(0);
    burnCpu(100);
    sampler->sample();
    const double cpuUsagePercent = sampler->getCpuUsagePercent();
    CTEST_ASSERT(cpuUsagePercent >= 0.0 && cpuUsagePercent <= 100.0);
    const double gpuUsagePercent = sampler->getGpuUsagePercent();
    CTEST_ASSERT(gpuUsagePercent >= 0.0 && gpuUsagePercent <= 100.0);
    // a gpu-less process reports no gpu measure and a flat zero, never garbage
    if (!sampler->isGpuMeasureAvailable()) {
        CTEST_ASSERT(gpuUsagePercent == 0.0);
    }
    return true;
}

// unit() releases the platform state and clears the served measures : a
// later sample() is a no-op, not a crash on the freed state
bool TestEzHwm_SampleAfterUnitIsSafe() {
    ez::hwm::Sampler::SamplerPtr sampler = ez::hwm::Sampler::create();
    CTEST_ASSERT(sampler != nullptr);
    sampler->setMinSampleIntervalMs(0);
    burnCpu(100);
    sampler->sample();
    CTEST_ASSERT(sampler->getCpuUsagePercent() > 0.0);
    sampler->unit();
    CTEST_ASSERT(sampler->getCpuUsagePercent() == 0.0);
    CTEST_ASSERT(!sampler->isGpuMeasureAvailable());
    sampler->sample();  // no platform state left : must stay a no-op
    CTEST_ASSERT(sampler->getCpuUsagePercent() == 0.0);
    return true;
}

// the use of a gpu by a process in the samples nvml gives : its busiest sample, the others ignored, 0 when none is its
bool TestEzHwm_NvmlTakesTheBusiestSampleOfTheProcess() {
#if defined(__linux__)
    typedef ez::hwm::detail::NvmlProcessUtilizationSample Sample;
    std::vector<Sample> samples(4);
    samples[0].pid = 12u;
    samples[0].smUtil = 30u;
    samples[1].pid = 99u;
    samples[1].smUtil = 80u;
    samples[2].pid = 12u;
    samples[2].smUtil = 45u;
    samples[3].pid = 12u;
    samples[3].smUtil = 10u;
    CTEST_ASSERT(ez::hwm::detail::nvmlProcessPercentOf(samples, 12u) == 45.0);
    CTEST_ASSERT(ez::hwm::detail::nvmlProcessPercentOf(samples, 99u) == 80.0);
    CTEST_ASSERT(ez::hwm::detail::nvmlProcessPercentOf(samples, 7u) == 0.0);
    CTEST_ASSERT(ez::hwm::detail::nvmlProcessPercentOf(std::vector<Sample>(), 12u) == 0.0);
#endif
    return true;
}

// a library that is not there is no nvml : nothing loaded, nothing read
bool TestEzHwm_NvmlFromAMissingLibraryIsNotLoaded() {
#if defined(__linux__)
    ez::hwm::detail::NvmlApi api;
    CTEST_ASSERT(!api.load("libezlibs_no_such_nvml.so.1"));
    CTEST_ASSERT(!api.isLoaded());
    double percent = -1.0;
    CTEST_ASSERT(!api.readProcessPercent(1u, percent));
    CTEST_ASSERT(percent == -1.0);
#endif
    return true;
}

// on a machine whose nvidia driver ships nvml, the gpu measure stands though the drm engine counters give nothing
// (the nvidia driver gives none) : the sampler says it is available, and reads a percent within its range. a machine
// without nvml has nothing to check here
bool TestEzHwm_TheGpuMeasureStandsThroughNvml() {
#if defined(__linux__)
    ez::hwm::detail::NvmlApi probe;
    if (!probe.load(ez::hwm::detail::kNvmlLibraryName)) {
        return true;
    }
    double percent = -1.0;
    CTEST_ASSERT(probe.readProcessPercent(static_cast<unsigned int>(getpid()), percent) && (percent >= 0.0));
    probe.unload();
    auto sampler = ez::hwm::Sampler::create();
    CTEST_ASSERT((sampler != nullptr) && sampler->isGpuMeasureAvailable());
    sampler->setMinSampleIntervalMs(0u);
    burnCpu(50);
    sampler->sample();
    CTEST_ASSERT((sampler->getGpuUsagePercent() >= 0.0) && (sampler->getGpuUsagePercent() <= 100.0));
#endif
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzHwm(const std::string& vTest) {
    IfTestExist(TestEzHwm_CreateReturnsInitializedSampler);
    else IfTestExist(TestEzHwm_PercentsStayInRange);
    else IfTestExist(TestEzHwm_SampleAfterUnitIsSafe);
    else IfTestExist(TestEzHwm_NvmlTakesTheBusiestSampleOfTheProcess);
    else IfTestExist(TestEzHwm_NvmlFromAMissingLibraryIsNotLoaded);
    else IfTestExist(TestEzHwm_TheGpuMeasureStandsThroughNvml);
    return false;
}
