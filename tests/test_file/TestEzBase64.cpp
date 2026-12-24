#include <TestEzBase64.h>

#include <ezlibs/ezBase64.hpp>
#include <ezlibs/ezCTest.hpp>

#include <cstdint>
#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

static std::vector<uint8_t> bytesOf(const std::string& aText) {
    return std::vector<uint8_t>(aText.begin(), aText.end());
}

static bool decodesTo(const std::string& aText, const std::string& aExpected) {
    std::vector<uint8_t> bytes;
    return ez::base64::decode(aText, bytes) && (bytes == bytesOf(aExpected));
}

// the test vectors of RFC 4648, section 10 : every padding case, both ways
bool TestEzBase64_Rfc4648() {
    const char* const texts[] = {"", "f", "fo", "foo", "foob", "fooba", "foobar"};
    const char* const codes[] = {"", "Zg==", "Zm8=", "Zm9v", "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy"};
    for (size_t idx = 0U; idx < 7U; ++idx) {
        CTEST_ASSERT(ez::base64::encode(bytesOf(texts[idx])) == codes[idx]);
        CTEST_ASSERT(decodesTo(codes[idx], texts[idx]));
    }
    return true;
}

// any byte comes back as it was, the padding there or not
bool TestEzBase64_RoundTrip() {
    std::vector<uint8_t> all;
    for (uint32_t value = 0U; value < 256U; ++value) {
        all.push_back(static_cast<uint8_t>(value));
    }
    const auto code = ez::base64::encode(all);
    std::vector<uint8_t> back;
    CTEST_ASSERT(ez::base64::decode(code, back) && (back == all));
    CTEST_ASSERT(decodesTo("Zm9vYg", "foob"));
    CTEST_ASSERT(decodesTo("Zm9vYmE", "fooba"));
    return true;
}

// a text that is no base64 is refused, the bytes left as they were
bool TestEzBase64_Refusals() {
    std::vector<uint8_t> bytes(1U, 42U);
    CTEST_ASSERT(!ez::base64::decode("Zm9v!", bytes));     // out of the alphabet
    CTEST_ASSERT(!ez::base64::decode("Zg=a", bytes));      // a padding before the end
    CTEST_ASSERT(!ez::base64::decode("Zm9vY", bytes));     // one character alone at the end
    CTEST_ASSERT(!ez::base64::decode("Zg=", bytes));       // a padded text that is no whole quad
    CTEST_ASSERT(!ez::base64::decode("Zm 9v", bytes));     // a space
    CTEST_ASSERT((bytes.size() == 1U) && (bytes[0] == 42U));
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzBase64(const std::string& vTest) {
    IfTestExist(TestEzBase64_Rfc4648);
    else IfTestExist(TestEzBase64_RoundTrip);
    else IfTestExist(TestEzBase64_Refusals);
    return false;
}
