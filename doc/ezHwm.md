# ezHwm

The cpu and gpu use of the process itself, in one header : `include/ezlibs/ezHwm.hpp`, namespace `ez::hwm`, C++11.

- `Sampler::create()` : a sampler started, nvml its gpu measure on linux when needed ; `Sampler::create(name)` reads
  nvml from that library, an empty name : no nvml (`getDefaultNvmlLibraryName()` : `libnvidia-ml.so.1`) ;
  `sample()` measures again (no more often than `setMinSampleIntervalMs`,
  500 ms by default, 0 at each call), `getCpuUsagePercent()` and `getGpuUsagePercent()` give the last measures, from 0
  to 100, `isGpuMeasureAvailable()` says whether the gpu is measured at all.
- The cpu : the time the process spent on the cpus over the time elapsed, divided by the count of the cpus.
- The gpu :
  - Windows : the `GPU Engine` counters of the process (pdh), any vendor ;
  - Linux : the `drm-engine-*` counters of the files the process opened on a gpu (`/proc/self/fdinfo`), given by the
    drm drivers that publish them (intel, amd) ; when none gives any (the nvidia driver publishes none), nvml, the
    library the nvidia driver ships (`libnvidia-ml.so.1`), loaded at run time only when it is there, nothing needed
    to build : the busiest sample of the process on each gpu, summed over the gpus ;
  - elsewhere (the web, an unknown os) : nothing measured, the gpu measure not available.
- A gpu the sampler cannot measure at its start (no gpu opened yet by the process) is looked for again at each
  `sample()` : found, it is measured from the next one. nvml is tried at the start only.
- The `drm-engine-capacity-*` lines say how many engines of a kind there are : no busy time, never counted.
