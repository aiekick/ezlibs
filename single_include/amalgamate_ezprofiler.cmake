# The amalgamation of ezProfiler : one self-contained header, single_include/ezProfiler.hpp,
# made from include/ezlibs/ezProfiler/all.hpp
# and all it includes : the cpu, the gpu, opengl and vulkan.
#
#   cmake -DEZ_PROFILER_MODE=write -P single_include/amalgamate_ezprofiler.cmake   writes it, the default
#   cmake -DEZ_PROFILER_MODE=check -P single_include/amalgamate_ezprofiler.cmake   fails when it is stale

cmake_minimum_required(VERSION 3.10)

if(NOT DEFINED EZ_PROFILER_MODE)
    set(EZ_PROFILER_MODE "write")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/amalgamate.cmake")
ez_amalgamate(ezProfiler ezProfiler/all.hpp "" "${EZ_PROFILER_MODE}" amalgamate_ezprofiler)
