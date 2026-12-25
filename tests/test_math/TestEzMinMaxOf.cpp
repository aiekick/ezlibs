// the suite defines NOMINMAX for every file : this one takes it back, so windows.h brings its
// macros min(a, b) and max(a, b) BEFORE ezLibs, the case minOf / maxOf exist for
#ifdef _WIN32
#undef NOMINMAX
#include <windows.h>
#endif

#include <TestEzMinMaxOf.h>
#include <ezlibs/ezMath/ezMath.hpp>
#include <ezlibs/ezCTest.hpp>

#include <cstdint>
#include <string>

////////////////////////////////////////////////////////////////////////////
//// Tests /////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

// the bounds of the integer types, fixed by their width
bool TestEzMinMaxOf_Integers() {
    CTEST_ASSERT(ez::math::minOf<uint8_t>() == 0U);
    CTEST_ASSERT(ez::math::maxOf<uint8_t>() == 255U);
    CTEST_ASSERT(ez::math::minOf<int8_t>() == -128);
    CTEST_ASSERT(ez::math::maxOf<int8_t>() == 127);
    CTEST_ASSERT(ez::math::minOf<int32_t>() == (-2147483647 - 1));
    CTEST_ASSERT(ez::math::maxOf<int32_t>() == 2147483647);
    CTEST_ASSERT(ez::math::minOf<uint64_t>() == 0U);
    CTEST_ASSERT(ez::math::maxOf<uint64_t>() == ~static_cast<uint64_t>(0U));
    return true;
}

// for the floating types, min is the smallest POSITIVE normal value (as std::numeric_limits says), max the largest finite one
bool TestEzMinMaxOf_Floats() {
    CTEST_ASSERT(ez::math::minOf<float>() > 0.0f);
    CTEST_ASSERT(ez::math::minOf<float>() < 1.0e-37f);
    CTEST_ASSERT(ez::math::maxOf<float>() > 3.0e38f);
    CTEST_ASSERT(ez::math::minOf<double>() > 0.0);
    CTEST_ASSERT(ez::math::minOf<double>() < 1.0e-307);
    CTEST_ASSERT(ez::math::maxOf<double>() > 1.0e308);
    return true;
}

// both are known at compile time
bool TestEzMinMaxOf_Constexpr() {
    static_assert(ez::math::maxOf<uint8_t>() == 255U, "maxOf must be constexpr");
    static_assert(ez::math::minOf<int8_t>() == -128, "minOf must be constexpr");
    return true;
}

// this file includes windows.h with its macros before ezMath : it builds, and the values are right
bool TestEzMinMaxOf_SurviveTheWindowsMacros() {
#ifdef _WIN32
#if !defined(min) || !defined(max)
    CTEST_ASSERT_MESSAGE(false, "the fixture lost the macros min / max of windows.h : this test proves nothing");
#endif
#endif
    CTEST_ASSERT(ez::math::minOf<int16_t>() == -32768);
    CTEST_ASSERT(ez::math::maxOf<int16_t>() == 32767);
    return true;
}

////////////////////////////////////////////////////////////////////////////
//// Dispatch //////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzMinMaxOf(const std::string& vTest) {
    IfTestExist(TestEzMinMaxOf_Integers);
    else IfTestExist(TestEzMinMaxOf_Floats);
    else IfTestExist(TestEzMinMaxOf_Constexpr);
    else IfTestExist(TestEzMinMaxOf_SurviveTheWindowsMacros);
    return false;
}
