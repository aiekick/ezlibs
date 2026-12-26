#include "TestEzDesktop.h"

#include <ezlibs/ezDesktop.hpp>
#include <ezlibs/ezCTest.hpp>

#ifdef LINUX_OS
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <ftw.h>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>
#endif

#ifdef LINUX_OS

namespace {

int removeOne(const char* apPath, const struct stat* /*apInfos*/, int /*aFlag*/, struct FTW* /*apWalk*/) {
    return std::remove(apPath);
}

// a folder of its own for a test, under the temporary folder of the system, removed with all it holds at its end
class FixtureFolder {
public:
    FixtureFolder() {
        char path[] = "/tmp/ezDesktopXXXXXX";
        const char* pMade = mkdtemp(path);
        m_path = (pMade != nullptr) ? std::string(pMade) : std::string();
    }
    ~FixtureFolder() {
        if (!m_path.empty()) {
            nftw(m_path.c_str(), removeOne, 16, FTW_DEPTH | FTW_PHYS);
        }
    }
    const std::string& path() const {
        return m_path;
    }

private:
    std::string m_path;
};

std::string readOf(const std::string& aPath) {
    std::ifstream file(aPath, std::ios::binary);
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

bool exists(const std::string& aPath) {
    struct stat infos {};
    return (stat(aPath.c_str(), &infos) == 0);
}

void writeOf(const std::string& aPath, const std::string& aText) {
    std::ofstream file(aPath, std::ios::binary | std::ios::trunc);
    file << aText;
}

ez::desktop::Entry entryOf() {
    ez::desktop::Entry entry;
    entry.id = "ezApp";
    entry.name = "ez app";
    entry.comment = "an app";
    entry.categories = "Graphics;";
    entry.iconSvg = "<svg/>";
    entry.prefersNonDefaultGpu = true;
    return entry;
}

}  // namespace

// the launcher says the program quoted, the icon by its path, and the windows it is known by
bool TestEzDesktop_EntryText() {
    auto entry = entryOf();
    const auto text = ez::desktop::getEntryText(entry, "/opt/ez app/ezApp", "/icons/ezApp.svg");
    CTEST_ASSERT(text.find("[Desktop Entry]\nType=Application\n") == 0U);
    CTEST_ASSERT(text.find("Name=ez app\n") != std::string::npos);
    CTEST_ASSERT(text.find("Comment=an app\n") != std::string::npos);
    CTEST_ASSERT(text.find("Exec=\"/opt/ez app/ezApp\"\n") != std::string::npos);
    CTEST_ASSERT(text.find("Icon=/icons/ezApp.svg\n") != std::string::npos);
    CTEST_ASSERT(text.find("Categories=Graphics;\n") != std::string::npos);
    CTEST_ASSERT(text.find("StartupWMClass=ezApp\n") != std::string::npos);
    CTEST_ASSERT(text.find("PrefersNonDefaultGPU=true\n") != std::string::npos);
    entry.prefersNonDefaultGpu = false;
    entry.comment.clear();
    const auto plain = ez::desktop::getEntryText(entry, "/ezApp", "/ezApp.svg");
    CTEST_ASSERT((plain.find("PrefersNonDefaultGPU") == std::string::npos) && (plain.find("Comment=") == std::string::npos));
    return true;
}

// the launcher and the icon are put in the folder of the user, the launcher naming the icon by its path ; a second
// install writes nothing
bool TestEzDesktop_Install() {
    const FixtureFolder folder;
    const auto& root = folder.path();
    CTEST_ASSERT(!root.empty());
    ez::desktop::Places places;
    places.userData = root + "/user";
    places.systemData = {root + "/system"};
    const auto entry = entryOf();
    CTEST_ASSERT(ez::desktop::install(entry, "/opt/ezApp", places).empty());
    const auto entryPath = places.userData + "/applications/ezApp.desktop";
    const auto iconPath = places.userData + "/icons/hicolor/scalable/apps/ezApp.svg";
    CTEST_ASSERT(readOf(iconPath) == "<svg/>");
    CTEST_ASSERT(readOf(entryPath) == ez::desktop::getEntryText(entry, "/opt/ezApp", iconPath));
    auto written = true;
    CTEST_ASSERT(ez::desktop::writeIfChanged(entryPath, readOf(entryPath), written) && !written);
    CTEST_ASSERT(ez::desktop::writeIfChanged(entryPath, "other", written) && written && (readOf(entryPath) == "other"));
    return true;
}

// a launcher of its id installed for everyone : the one the app made is removed, one the user wrote stays
bool TestEzDesktop_SystemHidesOurs() {
    const FixtureFolder folder;
    const auto& root = folder.path();
    ez::desktop::Places places;
    places.userData = root + "/user";
    places.systemData = {root + "/none", root + "/system"};
    const auto entry = entryOf();
    CTEST_ASSERT(ez::desktop::install(entry, "/opt/ezApp", places).empty());
    const auto entryPath = places.userData + "/applications/ezApp.desktop";
    const auto iconPath = places.userData + "/icons/hicolor/scalable/apps/ezApp.svg";
    CTEST_ASSERT(mkdir((root + "/system").c_str(), 0755) == 0);
    CTEST_ASSERT(mkdir((root + "/system/applications").c_str(), 0755) == 0);
    writeOf(root + "/system/applications/ezApp.desktop", "[Desktop Entry]\n");
    // another program : still the one the app made
    CTEST_ASSERT(ez::desktop::install(entry, "/elsewhere/ezApp", places).empty());
    CTEST_ASSERT(!exists(entryPath) && !exists(iconPath));
    // one the user wrote
    std::remove((root + "/system/applications/ezApp.desktop").c_str());
    CTEST_ASSERT(ez::desktop::install(entry, "/opt/ezApp", places).empty());
    writeOf(entryPath, "[Desktop Entry]\nName=mine\n");
    writeOf(root + "/system/applications/ezApp.desktop", "[Desktop Entry]\n");
    CTEST_ASSERT(ez::desktop::install(entry, "/opt/ezApp", places).empty());
    CTEST_ASSERT(readOf(entryPath) == "[Desktop Entry]\nName=mine\n");
    return true;
}

// what the file cannot say is refused, nothing written : an id that names no file, a program or a name with a quote,
// a dollar, a percent, a backslash, a new line
bool TestEzDesktop_RefusesWhatTheFileCannotSay() {
    const FixtureFolder folder;
    const auto& root = folder.path();
    ez::desktop::Places places;
    places.userData = root + "/user";
    auto entry = entryOf();
    CTEST_ASSERT(!ez::desktop::install(entry, "/opt/$HOME/ezApp", places).empty());
    CTEST_ASSERT(!ez::desktop::install(entry, "/opt/\"ezApp", places).empty());
    CTEST_ASSERT(!ez::desktop::install(entry, "", places).empty());
    entry.name = "ez\napp";
    CTEST_ASSERT(!ez::desktop::install(entry, "/opt/ezApp", places).empty());
    entry = entryOf();
    entry.id = "ez app";
    CTEST_ASSERT(!ez::desktop::install(entry, "/opt/ezApp", places).empty());
    entry.id = "../ezApp";
    CTEST_ASSERT(!ez::desktop::install(entry, "/opt/ezApp", places).empty());
    CTEST_ASSERT(!exists(places.userData));
    places.userData.clear();
    CTEST_ASSERT(!ez::desktop::install(entryOf(), "/opt/ezApp", places).empty());
    return true;
}

// the program running is known by its full path
bool TestEzDesktop_CurrentProgram() {
    const auto program = ez::desktop::getCurrentProgram();
    CTEST_ASSERT((!program.empty()) && (program[0] == '/') && exists(program));
    return true;
}

#endif  // LINUX_OS

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzDesktop(const std::string& vTest) {
#ifdef LINUX_OS
    IfTestExist(TestEzDesktop_EntryText);
    else IfTestExist(TestEzDesktop_Install);
    else IfTestExist(TestEzDesktop_SystemHidesOurs);
    else IfTestExist(TestEzDesktop_RefusesWhatTheFileCannotSay);
    else IfTestExist(TestEzDesktop_CurrentProgram);
    return false;
#else
    (void)vTest;
    return true;
#endif
}
