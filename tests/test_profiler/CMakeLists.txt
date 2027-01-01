cmake_minimum_required(VERSION 3.10)

set(PROJECT EzLibs_TestProfiler)
enable_language(C CXX)
project(${PROJECT} CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_definitions(-DNOMINMAX)
endif()

find_package(Threads REQUIRED)

file(GLOB_RECURSE PROJECT_TEST_SRC_RECURSE 
	${CMAKE_CURRENT_SOURCE_DIR}/*.cpp 
	${CMAKE_CURRENT_SOURCE_DIR}/*.h)
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX Src FILES ${PROJECT_TEST_SRC_RECURSE})

file(GLOB SRC_RECURSE 
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezProfiler/*.hpp)
source_group(TREE ${EZ_LIBS_INCLUDE_DIR}/ezlibs PREFIX Libs FILES ${SRC_RECURSE})

add_executable(${PROJECT} 
	${SRC_RECURSE}
	${PROJECT_TEST_SRC_RECURSE}
)

set_target_properties(${PROJECT} PROPERTIES FOLDER tests/ezlibs)

target_include_directories(${PROJECT} PRIVATE 
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(${PROJECT} PRIVATE Threads::Threads)

StageBuildInc()

##########################################################
## TESTS PROFILER ZONES ##################################
##########################################################

AddTest(TestEzProfilerZones_Tree)
AddTest(TestEzProfilerZones_Labels)
AddTest(TestEzProfilerZones_LongName)
AddTest(TestEzProfilerZones_TooManyNames)
AddTest(TestEzProfilerZones_EveryCallIsKept)
AddTest(TestEzProfilerZones_SameIdEachFrame)
AddTest(TestEzProfilerZones_KeyTellsApart)
AddTest(TestEzProfilerZones_TwoInOneBlock)
AddTest(TestEzProfilerZones_StillRunning)

##########################################################
## TESTS PROFILER FRAMES #################################
##########################################################

AddTest(TestEzProfilerFrames_Numbers)
AddTest(TestEzProfilerFrames_NestedIsAZone)
AddTest(TestEzProfilerFrames_History)
AddTest(TestEzProfilerFrames_NoFrameIsBounded)
AddTest(TestEzProfilerFrames_Averages)
AddTest(TestEzProfilerFrames_AveragesForget)

##########################################################
## TESTS PROFILER SWITCH #################################
##########################################################

AddTest(TestEzProfilerSwitch_OffByDefault)
AddTest(TestEzProfilerSwitch_OffLooksAtNothing)
AddTest(TestEzProfilerSwitch_OffScopeWritesNothing)
AddTest(TestEzProfilerSwitch_PauseEndsTheFrame)
AddTest(TestEzProfilerSwitch_StartInsideAFrame)
AddTest(TestEzProfilerSwitch_ClearWithOpenZones)
AddTest(TestEzProfilerSwitch_Stripped)

##########################################################
## TESTS PROFILER LIMITS #################################
##########################################################

AddTest(TestEzProfilerLimits_FullRing)
AddTest(TestEzProfilerLimits_HugeTree)
AddTest(TestEzProfilerLimits_Settings)

##########################################################
## TESTS PROFILER THREADS ################################
##########################################################

AddTest(TestEzProfilerThreads_OneTrackEach)
AddTest(TestEzProfilerThreads_EndedThreadStays)
AddTest(TestEzProfilerThreads_ManyShortThreads)
AddTest(TestEzProfilerThreads_CollectWhileWriting)
AddTest(TestEzProfilerThreads_SwitchWhileWriting)
AddTest(TestEzProfilerThreads_TwoProfilers)
AddTest(TestEzProfilerThreads_LabelsOutliveTheProfiler)

##########################################################
## TESTS PROFILER GPU ####################################
##########################################################

AddTest(TestEzProfilerGpu_LikeAThread)
AddTest(TestEzProfilerGpu_OwnTrackBesideTheThread)
AddTest(TestEzProfilerGpu_TimesComeLater)
AddTest(TestEzProfilerGpu_OpenZoneIsWaited)
AddTest(TestEzProfilerGpu_DelayIsBounded)
AddTest(TestEzProfilerGpu_TimersRunOut)
AddTest(TestEzProfilerGpu_CollectComesLate)
AddTest(TestEzProfilerGpu_ClockShift)
AddTest(TestEzProfilerGpu_ClockFromZero)
AddTest(TestEzProfilerGpu_OtherContextCurrent)
AddTest(TestEzProfilerGpu_WorkerGoesToSleep)
AddTest(TestEzProfilerGpu_PauseThenResolve)
AddTest(TestEzProfilerGpu_OffLooksAtNothing)
AddTest(TestEzProfilerGpu_EndedContextStays)
AddTest(TestEzProfilerGpu_ProfilerGoesFirst)
AddTest(TestEzProfilerGpu_ContextsOnThreads)

##########################################################
## TESTS PROFILER VULKAN #################################
##########################################################

AddTest(TestEzProfilerVulkan_Times)
AddTest(TestEzProfilerVulkan_NotSentYet)
AddTest(TestEzProfilerVulkan_NeverSent)
AddTest(TestEzProfilerVulkan_CounterTurns)
AddTest(TestEzProfilerVulkan_CommandBuffers)
AddTest(TestEzProfilerVulkan_Refused)
AddTest(TestEzProfilerVulkan_End)

##########################################################
## AMALGAMATION ##########################################
##########################################################

# the amalgamation committed in single_include/ is the one the sources make
add_test(NAME TestEzProfilerAmalgamation_UpToDate
	COMMAND ${CMAKE_COMMAND} -DEZ_PROFILER_MODE=check -P ${EZ_LIBS_INCLUDE_DIR}/../single_include/amalgamate_ezprofiler.cmake)
set_tests_properties(TestEzProfilerAmalgamation_UpToDate PROPERTIES LABELS ezlibs)
