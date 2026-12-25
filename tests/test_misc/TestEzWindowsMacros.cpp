// the suite defines NOMINMAX for every file : this one takes it back, so windows.h brings its
// macros min(a, b) and max(a, b) BEFORE ezLibs, as in an app that includes windows.h first
#ifdef _WIN32
#undef NOMINMAX
#include <windows.h>
#endif

#include <ezlibs/ezArgs.hpp>
#include <ezlibs/ezMath/ezMath.hpp>
#include <ezlibs/ezCTest.hpp>

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////
//// Tests /////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

// this file builds only if ezArgs and ezSdf survive the macros : then their max bounds work
bool TestEzWindowsMacros_ArgsAndSdfSurviveTheMacros() {
#ifdef _WIN32
#ifndef max
    CTEST_ASSERT_MESSAGE(false, "the fixture lost the macro max of windows.h : this test proves nothing");
#endif
#endif
    // ezArgs : an unlimited array option, bounded by the largest size_t
    ez::Args args("TestEzWindowsMacros");
    args.addOptional("--values").delimiter(' ').arrayUnlimited().help("some values", "values");
    std::vector<std::string> argvStrings = {"TestEzWindowsMacros", "--values", "a", "b", "c"};
    std::vector<char*> argv;
    for (auto& arg : argvStrings) {
        argv.push_back(&arg[0]);
    }
    CTEST_ASSERT(args.parse(static_cast<int32_t>(argv.size()), argv.data()));
    CTEST_ASSERT(args.isPresent("--values"));
    // ezSdf : no box at all, no obstacle anywhere, the largest distance
    const std::vector<ez::math::AABB<float>> noBoxes;
    CTEST_ASSERT(ez::math::sdfToBoxes(ez::math::vec2<float>(1.0f, 2.0f), noBoxes) == (std::numeric_limits<float>::max)());
    return true;
}

////////////////////////////////////////////////////////////////////////////
//// Dispatch //////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzWindowsMacros(const std::string& vTest) {
    IfTestExist(TestEzWindowsMacros_ArgsAndSdfSurviveTheMacros);
    return false;
}
