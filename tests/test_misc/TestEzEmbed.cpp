#include <TestEzEmbed.h>

#include <ezlibs/ezEmbed.hpp>
#include <ezlibs/ezCTest.hpp>

#include <cstring>
#include <string>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#ifndef WINDOWS_OS

// a resource embedded by ezEmbedResources (tests/res/ezEmbed.txt, as TEST_TEXT of the type TXT) gives its bytes back,
// whole, followed by a nul that is not counted
bool TestEzEmbed_AnEmbeddedResourceGivesItsBytes() {
    const uint8_t* pData = nullptr;
    size_t size = 0U;
    CTEST_ASSERT(ez::embed::LoadResourceToMemory("TEST_TEXT", "TXT", &pData, &size));
    const std::string expected = "ezEmbed resource\n";
    CTEST_ASSERT(size == expected.size());
    CTEST_ASSERT(std::memcmp(pData, expected.data(), size) == 0);
    CTEST_ASSERT(pData[size] == 0U);
    return true;
}

// a resource is found by its name AND its type ; an unknown one gives nothing and leaves the outputs alone
bool TestEzEmbed_AnUnknownResourceGivesNothing() {
    const uint8_t* pData = nullptr;
    size_t size = 7U;
    CTEST_ASSERT(!ez::embed::LoadResourceToMemory("TEST_TEXT", "PNG", &pData, &size));
    CTEST_ASSERT(!ez::embed::LoadResourceToMemory("NO_SUCH_RESOURCE", "TXT", &pData, &size));
    CTEST_ASSERT((pData == nullptr) && (size == 7U));
    CTEST_ASSERT(!ez::embed::LoadResourceToMemory("TEST_TEXT", "TXT", nullptr, &size));
    return true;
}

#endif  // WINDOWS_OS

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzEmbed(const std::string& vTest) {
#ifndef WINDOWS_OS
    IfTestExist(TestEzEmbed_AnEmbeddedResourceGivesItsBytes);
    else IfTestExist(TestEzEmbed_AnUnknownResourceGivesNothing);
#else
    (void)vTest;
#endif
    return false;
}
