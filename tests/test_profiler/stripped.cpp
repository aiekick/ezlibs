// this unit is built as a release without its profiler
#define EZ_PROFILER_STRIP
#include <ezlibs/ezProfiler/gpu.hpp>

#include <cstdint>

int32_t runStripped();

int32_t runStripped() {
    int32_t callCount = 0;
    EZ_PROFILER_THREAD("stripped");
    EZ_PROFILER_FRAME("app", "frame");
    EZ_PROFILER_SCOPE("app", "zone %d", ++callCount);
    EZ_PROFILER_SCOPE_KEY(&callCount, "app", "zone %d", ++callCount);
    EZ_PROFILER_GPU_SCOPE("app", "zone %d", ++callCount);
    EZ_PROFILER_GPU_SCOPE_KEY(&callCount, "app", "zone %d", ++callCount);
    EZ_PROFILER_GPU_RESOLVE();
    return callCount;
}
