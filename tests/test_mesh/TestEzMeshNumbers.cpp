#include <TestEzMesh.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezMesh/mesh.hpp>

#include <clocale>
#include <cmath>
#include <cstring>
#include <string>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

static bool readsAs(const char* apText, double aExpected, size_t aLength) {
    const char* cursor = apText;
    double value = 0.0;
    if (!ez::mesh::Numbers::readDouble(cursor, apText + std::strlen(apText), value)) {
        return false;
    }
    return (std::fabs(value - aExpected) <= (std::fabs(aExpected) * 1e-12)) && (static_cast<size_t>(cursor - apText) == aLength);
}

// a number written with a dot, whatever the locale of the app : its sign, its fraction, its exponent ; what follows
// it is left
bool TestEzMeshNumbers_ReadWithADot() {
    const auto* pBefore = std::setlocale(LC_NUMERIC, nullptr);
    const std::string before = (pBefore != nullptr) ? pBefore : "C";
    // a locale whose decimal point is a comma, when the machine has one
    if (std::setlocale(LC_NUMERIC, "fr_FR.UTF-8") == nullptr) {
        std::setlocale(LC_NUMERIC, "de_DE.UTF-8");
    }
    CTEST_ASSERT(readsAs("0.5", 0.5, 3U));
    CTEST_ASSERT(readsAs("-12.25 7", -12.25, 6U));
    CTEST_ASSERT(readsAs("+.25", 0.25, 4U));
    CTEST_ASSERT(readsAs("3.", 3.0, 2U));
    CTEST_ASSERT(readsAs("1e-3", 0.001, 4U));
    CTEST_ASSERT(readsAs("-2.5E+2/", -250.0, 7U));
    CTEST_ASSERT(readsAs("1e", 1.0, 1U));  // an e that starts no exponent ends the number
    CTEST_ASSERT(readsAs("0.123456789012345678901", 0.123456789012345678901, 23U));
    CTEST_ASSERT(readsAs("123456789012345678901234", 123456789012345678901234.0, 24U));
    std::setlocale(LC_NUMERIC, before.c_str());
    const char* text = "-42/7";
    int64_t integer = 0;
    CTEST_ASSERT(ez::mesh::Numbers::readInteger(text, text + 5, integer) && (integer == -42) && (*text == '/'));
    return true;
}

// what is no number is refused, the cursor left on it
bool TestEzMeshNumbers_Refusals() {
    const char* const texts[] = {"abc", "-", ".", "+e3", ""};
    for (const auto* pText : texts) {
        const char* cursor = pText;
        double value = 0.0;
        CTEST_ASSERT(!ez::mesh::Numbers::readDouble(cursor, pText + std::strlen(pText), value));
        CTEST_ASSERT(cursor == pText);
    }
    const char* text = "x1";
    int64_t integer = 0;
    CTEST_ASSERT(!ez::mesh::Numbers::readInteger(text, text + 2, integer) && (*text == 'x'));
    // nan and inf as some writers give them
    const char* named = "nan inf";
    double value = 0.0;
    CTEST_ASSERT(ez::mesh::Numbers::readDouble(named, named + 7, value) && std::isnan(value));
    ++named;
    CTEST_ASSERT(ez::mesh::Numbers::readDouble(named, named + 3, value) && std::isinf(value));
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzMeshNumbers(const std::string& vTest) {
    IfTestExist(TestEzMeshNumbers_ReadWithADot);
    else IfTestExist(TestEzMeshNumbers_Refusals);
    return false;
}
