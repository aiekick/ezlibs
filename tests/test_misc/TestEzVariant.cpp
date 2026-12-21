#include <TestEzVariant.h>

// ezVariant leans on ezStr and ezMath, as ezTools brings them
#include <ezlibs/ezStr.hpp>
#include <ezlibs/ezMath/ezMath.hpp>
#include <ezlibs/ezVariant.hpp>
#include <ezlibs/ezCTest.hpp>

#include <clocale>
#include <cmath>
#include <locale>
#include <string>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

namespace {

// the names a locale that writes its decimals with a comma goes by, glibc then msvc
const char* const sc_commaLocales[] = {"fr_FR.UTF-8", "fr_FR.utf8", "fr_FR", "de_DE.UTF-8", "de_DE.utf8", "French_France.1252", "fr-FR"};

// the c numeric locale of the process set to one that writes "0,5", the old one given back at the end of the scope.
// none installed on the machine : active stays false and the test only checks the reading under "C"
class CommaNumericLocale {
public:
    CommaNumericLocale() {
        const char* current = std::setlocale(LC_NUMERIC, nullptr);
        m_old = (current != nullptr) ? current : "C";
        for (const char* name : sc_commaLocales) {
            const char* set = std::setlocale(LC_NUMERIC, name);
            if (set != nullptr) {
                m_name = set;
                m_active = true;
                break;
            }
        }
    }
    ~CommaNumericLocale() {
        std::setlocale(LC_NUMERIC, m_old.c_str());
    }
    bool isActive() const {
        return m_active;
    }
    // the locale is still the one set : a call under test did not leave the process in another one
    bool isStillSet() const {
        const char* current = std::setlocale(LC_NUMERIC, nullptr);
        return !m_active || ((current != nullptr) && (m_name == current));
    }

private:
    std::string m_old;
    std::string m_name;
    bool m_active = false;
};

// the global c++ locale set to one that writes "0,5", the old one given back at the end of the scope
class CommaGlobalLocale {
public:
    CommaGlobalLocale() : m_old(std::locale()) {
        for (const char* name : sc_commaLocales) {
            try {
                std::locale::global(std::locale(name));
                m_active = true;
                break;
            } catch (...) {
            }
        }
    }
    ~CommaGlobalLocale() {
        std::locale::global(m_old);
    }
    bool isActive() const {
        return m_active;
    }

private:
    std::locale m_old;
    bool m_active = false;
};

// the variant under test : its template type only serves the math values, not read here
typedef ez::variant<float> Variant;

bool isNear(double aValue, double aExpected) {
    return std::fabs(aValue - aExpected) < 1e-6;
}

}  // namespace

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

// a number written with a dot is read the same whatever the c locale of the app
bool TestEzVariant_GetFReadsADotUnderACommaLocale() {
    CommaNumericLocale locale;
    const Variant value(std::string("0.25"));
    CTEST_ASSERT(isNear(value.GetF(), 0.25));
    CTEST_ASSERT(isNear(value.GetD(), 0.25));
    const Variant negative(std::string("-12.5"));
    CTEST_ASSERT(isNear(negative.GetF(), -12.5));
    CTEST_ASSERT(isNear(negative.GetD(), -12.5));
    return true;
}

// reading a number leaves the c locale of the app as it found it
bool TestEzVariant_GettersLeaveTheLocaleOfTheApp() {
    CommaNumericLocale locale;
    const Variant value(std::string("3.5"));
    (void)value.GetF();
    CTEST_ASSERT(locale.isStillSet());
    (void)value.GetD();
    CTEST_ASSERT(locale.isStillSet());
    (void)value.GetI();
    CTEST_ASSERT(locale.isStillSet());
    (void)value.GetL();
    CTEST_ASSERT(locale.isStillSet());
    return true;
}

// the integers keep what atoi read : the leading number, 0 for a text that is none
bool TestEzVariant_IntegersReadTheLeadingNumber() {
    CTEST_ASSERT(Variant(std::string("42")).GetI() == 42);
    CTEST_ASSERT(Variant(std::string("-7")).GetL() == -7L);
    CTEST_ASSERT(Variant(std::string("12abc")).GetI() == 12);
    CTEST_ASSERT(Variant(std::string("abc")).GetI() == 0);
    CTEST_ASSERT(Variant(std::string("")).GetL() == 0L);
    CTEST_ASSERT(isNear(Variant(std::string("abc")).GetF(), 0.0));
    return true;
}

// stringToNumber reads a dot whatever the global c++ locale of the app
bool TestEzVariant_StringToNumberReadsADotUnderACommaGlobalLocale() {
    CommaGlobalLocale locale;
    float floatValue = 0.0f;
    CTEST_ASSERT(ez::str::stringToNumber("3.25", floatValue));
    CTEST_ASSERT(isNear(floatValue, 3.25));
    double doubleValue = 0.0;
    CTEST_ASSERT(ez::str::stringToNumber("-0.125", doubleValue));
    CTEST_ASSERT(isNear(doubleValue, -0.125));
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzVariant(const std::string& vTest) {
    IfTestExist(TestEzVariant_GetFReadsADotUnderACommaLocale);
    else IfTestExist(TestEzVariant_GettersLeaveTheLocaleOfTheApp);
    else IfTestExist(TestEzVariant_IntegersReadTheLeadingNumber);
    else IfTestExist(TestEzVariant_StringToNumberReadsADotUnderACommaGlobalLocale);
    return false;
}
