# ezProfiler

Where the time goes, zone by zone, on every thread of an app. It measures and gives plain data : it draws nothing, and
knows nothing of who draws it. `include/ezlibs/ezProfiler/ezProfiler.hpp`, namespace `ez::profiler`, C++11.

Only the cpu for now, the gpu is described at the end.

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
|`Track`|one thread : its name, its past in trees, what it runs now, the averages of its zones|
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
|`eventsPerThread`|16384|what a thread can write between two collects, two per zone|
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

## The gpu, to come

Nothing of it is written yet. What it has to do, so that one shape serves OpenGL, Vulkan, DirectX and Metal :

|Step|OpenGL|Vulkan, DirectX 12|Metal|
|-|-|-|-|
|a track is|a context|a queue|a queue|
|a zone is written in|the current context|a command buffer, from any thread|an encoder|
|its two times are|`glQueryCounter`|timestamps in a query pool|samples in a counter buffer, between passes on some gpus|
|they are read|later, in the same context|once the fence of the frame is passed|once the command buffer is over|
|the clock is matched with the cpu by|`GL_TIMESTAMP`|calibrated timestamps|`sampleTimestamps`|

- The times are never waited for : they come a few frames later, and join the frame that asked for them by its number.
- The gpu gives the same `Track`, `Tree` and `Zone` as a thread : who draws them has nothing to learn.
- A gpu that has no timestamp says it, and only the cpu is measured.
