# ezProfiler

Where the time goes, zone by zone, on every thread of an app. It measures and gives plain data : it draws nothing, and
knows nothing of who draws it. `include/ezlibs/ezProfiler/ezProfiler.hpp`, namespace `ez::profiler`, C++11.

The cpu first, then the gpu, with OpenGL.

## One file

`single_include/ezProfiler.hpp` is the same library in ONE self-contained header,
the OpenGL tracks included : a project that does not have ezLibs copies it. It is
made from the sources, never edited :

```
cmake -DEZ_PROFILER_MODE=write -P single_include/amalgamate_ezprofiler.cmake
```

A program holds one ezProfiler : a file that meets two of them stops the build and
says so. `EZ_PROFILER_VERSION` changes when the api does, for the code that is
written for one.

## Measure

```cpp
#include <ezlibs/ezProfiler/ezProfiler.hpp>

void loop() {
    EZ_PROFILER_FRAME("app", "Frame");                 // one per turn of the main loop
    {
        EZ_PROFILER_SCOPE("render", "node %s", name);  // section, then a printf name ; until the end of the block
        draw();
    }
}

void worker() {
    EZ_PROFILER_THREAD("bake");  // the name of its track, at any time
    EZ_PROFILER_SCOPE("bake", "glyphs");
}
```

- `EZ_PROFILER_SCOPE_KEY(pointer, section, name, ...)` : two zones of the same name under the same parent, told apart by
  what they work on.
- Several scopes can live in one block : the next one is inside the one before.
- A frame opened inside a frame or inside a zone, or on another thread while one is open, is a plain zone.
- A name that is not a literal goes through `"%s"`.
- `EZ_PROFILER_STRIP` defined, the macros are empty.

## Read

```cpp
auto& profiler = ez::profiler::Profiler::ref();
profiler.setActive(panelIsVisible);  // off by default
profiler.collect();                  // once per frame, always from the same thread
for (const auto& track : profiler.getTracks()) {
    for (const auto* pTree : track.getTreesOfFrame(profiler.getFrames().back().number)) {
        for (const auto& zone : pTree->zones) {
            // zone.depth, zone.pLabel->name, zone.begin, zone.getDuration()
        }
    }
}
```

|Type|What it is|
|-|-|
|`Track`|one thread, or one context of the gpu : its name, its past in trees, what it runs now, the averages of its zones|
|`Tree`|a zone opened with none around it and all that ran inside, a parent before its children|
|`Zone`|one call. A zone called three times is there three times|
|`Frame`|one turn of the main loop. A tree says the frame it began in, 0 when none|
|`Average`|a zone over its last calls, by its `id` : the id is the same from one frame to the next|

Every time is in nanoseconds, on one clock for all the tracks. `getTracks` and `getFrames` hold until the next
`collect`. A copy of a track holds for good, its names too.

## Stop

- `setActive(false)` : nobody looks, nothing is measured.
- `setPaused(true)` : the past stays to be read. The frame that is open is measured to its end first : the last frame
  shown is never cut.
- `clear()` : the past goes, the threads go on.

## The cost

Off, a zone is one test : neither its name nor its arguments are looked at. On, it is two reads of the clock and two
writes in the memory of its own thread, with no lock. `EzLibs_TestProfiler cost` measures it on your machine.

## Settings

Given to `setSettings`, brought back in their bounds.

|Setting|Default|What it does|
|-|-|-|
|`averageFrames`|60|how many calls of a zone make its average|
|`eventsPerThread`|16384|what a track can take between two collects, two per zone|
|`maxEndedTracks`|32|the tracks kept once their thread is over|
|`maxFrames`|300|the past kept|
|`maxNameLength`|256|a longer name is cut, never in the middle of a character|
|`maxNamesPerThread`|4096|the different names of a thread, the others are `(other names)`|
|`maxZonesPerTrack`|65536|the past kept of one track, whatever the frames say|
|`pClock`|the steady clock|a function that gives nanoseconds|

`eventsPerThread`, `maxNameLength`, `maxNamesPerThread` and `pClock` are for the threads that write their first zone
after the call.

A zone there was no room for is lost with all that is inside, and counted in `Track::droppedZones` : a tree is never
wrong, it says what it lacks.

## Dynamic libraries

A plugin has its own profiler on windows. Its app gives it the right one : `Profiler::setCurrent(pProfilerOfTheApp)`,
and back to null before the profiler is destroyed. A thread keeps one track, whoever writes to it.

## The gpu

A context of the gpu is a track like a thread, with the same trees and the same zones, on the same clock. Only its times
come later : they are read a few frames after the commands, without ever waiting for them.

### OpenGL

`#include <ezlibs/ezProfiler/opengl.hpp>`. OpenGL 3.3 or `GL_ARB_timer_query`. It includes no header of opengl : it takes
its functions from the loader you give, `glfwGetProcAddress` or any other.

```cpp
// the context is current
std::string error;
auto pGpu = ez::profiler::GlTrack::create("gpu", glfwGetProcAddress, ez::profiler::Profiler::ref(), &error);
// null : this context measures no time, error says why. Only the cpu is measured then

void loop() {
    {
        EZ_PROFILER_FRAME("app", "Frame");
        EZ_PROFILER_GPU_SCOPE("render", "node %s", name);  // the commands of the block
        draw();
    }
    swapBuffers();
    EZ_PROFILER_GPU_RESOLVE();  // reads the times that came, even while nothing records
    profiler.collect();
}

pGpu.reset();  // while its context is still current
```

`EZ_PROFILER_GPU_SCOPE_KEY` is the one of the cpu. `EZ_PROFILER_STRIP` empties these macros too.

### Which frame to show

The last frame has no gpu time yet. `profiler.getLastCompleteFrame()` gives the last one that is whole, cpu and gpu ;
0 when there is none. `Track::waitingFrame` says what a track still waits for.

### Several contexts, shared or not

The timers of a context are not seen by the ones it shares its textures with : each context has its own track, made and
read on the thread where it is current.

```cpp
void worker() {
    makeCurrent(sharedContext);
    auto pGpu = ez::profiler::GlTrack::create("gpu bake", glfwGetProcAddress);
    while (waitForJob()) {
        {
            EZ_PROFILER_GPU_SCOPE("bake", "glyphs");
            bake();
        }
        pGpu->finish();  // waits for the times : this thread is about to sleep, nobody would read them
    }
}
```

- A thread that goes from one context to another says it : `GpuTrack::setCurrent(pTrack)`, null for none. A plugin says
  it too on its side.
- A context that moves to another thread takes its track with it : `setCurrent(nullptr)` on the first, then
  `setCurrent(pTrack)` on the second.
- The gpu shares itself between the contexts : a zone also counts the time the gpu spent on another one meanwhile.

### Good to know

- A begin is the moment the commands before it are done, an end the moment its own are done. The zones follow each other,
  and the commands that overlap on the gpu are counted once.
- A frame longer than `gpuTimers` loses zones, counted in `droppedZones`, like on the cpu.
- A context that stops reading its times holds the others back `maxGpuDelay` frames at most.
- `EzLibs_TestOpengl TestEzGL_Profiler_SharedContexts` is a whole example.

|Setting|Default|What it does|
|-|-|-|
|`gpuTimers`|16384|the times a track can wait for, two per zone|
|`gpuClockPeriod`|1000|in milliseconds, how often the clocks of the gpu and of the cpu are matched again|
|`maxGpuDelay`|10|in frames, a frame is not waited for past it|

The first two are for the tracks made after the call.

### Another api

`GpuTrack`, in `gpu.hpp`, holds all that is not opengl : the names, the order, the late times, the clocks. An api gives
three functions, `m_writeTimer`, `m_readTimer` and `m_readClocks`. Vulkan, DirectX and Metal are not written yet :

|Step|Vulkan, DirectX 12|Metal|
|-|-|-|
|a track is|a queue|a queue|
|a zone is written in|a command buffer, from any thread|an encoder|
|its two times are|timestamps in a query pool|samples in a counter buffer, between passes on some gpus|
|they are read|once the fence of the frame is passed|once the command buffer is over|
|the clocks are matched by|calibrated timestamps|`sampleTimestamps`|
