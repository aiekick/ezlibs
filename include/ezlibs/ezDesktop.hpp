#pragma once

/*
MIT License

Copyright (c) 2014-2026 Stephane Cuillerdier (aka aiekick)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

// ezDesktop is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

/*
the launcher of an app on a freedesktop desktop (linux) : a window gives the desktop its name only (the app id of
wayland, the WM_CLASS of x11), and the desktop finds the icon of the app in the .desktop file of that name, open or
pinned closed. the app puts its launcher and its icon in the folder of the user before its first window, the desktop
reading them once ; written only when they change, the desktop watching the folder. a launcher installed for everyone
hides it : the one of the app is then removed, if it is the one the app made
*/

#include "ezOS.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifdef LINUX_OS
#include <cerrno>
#include <climits>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ez {
namespace desktop {

// what the desktop shows of an app
struct Entry {
    std::string id;           // the name of its windows and of its files : letters, digits, '.', '_', '-'
    std::string name;         // what the menus show
    std::string comment;      // what they say of it
    std::string categories;   // as the menus read them : "Graphics;Development;"
    std::string iconSvg;      // the svg text of its icon
    bool prefersNonDefaultGpu{false};  // launched on the discrete gpu of a laptop
};

// where the desktop reads launchers and icons
struct Places {
    std::string userData;                 // XDG_DATA_HOME, else ~/.local/share
    std::vector<std::string> systemData;  // XDG_DATA_DIRS, else /usr/local/share and /usr/share
};

// the places the environment says
inline Places getPlacesOfEnvironment() {
    Places res;
    const char* pUser = std::getenv("XDG_DATA_HOME");
    const char* pHome = std::getenv("HOME");
    if ((pUser != nullptr) && (pUser[0] != '\0')) {
        res.userData = pUser;
    } else if ((pHome != nullptr) && (pHome[0] != '\0')) {
        res.userData = std::string(pHome) + "/.local/share";
    }
    const char* pSystem = std::getenv("XDG_DATA_DIRS");
    const std::string system = ((pSystem != nullptr) && (pSystem[0] != '\0')) ? std::string(pSystem) : std::string("/usr/local/share:/usr/share");
    std::stringstream ss(system);
    std::string dir;
    while (std::getline(ss, dir, ':')) {
        if (!dir.empty()) {
            res.systemData.push_back(dir);
        }
    }
    return res;
}

inline std::string getEntryPathIn(const std::string& aDataDir, const Entry& aEntry) {
    return aDataDir + "/applications/" + aEntry.id + ".desktop";
}

inline std::string getIconPathIn(const std::string& aDataDir, const Entry& aEntry) {
    return aDataDir + "/icons/hicolor/scalable/apps/" + aEntry.id + ".svg";
}

// an id that names a file and a window : not empty, letters, digits, '.', '_', '-'
inline bool isIdUsable(const std::string& aId) {
    if (aId.empty()) {
        return false;
    }
    for (const auto c : aId) {
        const auto letter = ((c >= 'a') && (c <= 'z')) || ((c >= 'A') && (c <= 'Z'));
        const auto digit = (c >= '0') && (c <= '9');
        if ((!letter) && (!digit) && (c != '.') && (c != '_') && (c != '-')) {
            return false;
        }
    }
    return true;
}

// a text the file says as it is : no control character, nothing that has another meaning in an Exec line
inline bool isTextPlain(const std::string& aText) {
    for (const auto c : aText) {
        if ((static_cast<unsigned char>(c) < 0x20U) || (c == 0x7F) || (c == '"') || (c == '`') || (c == '$') || (c == '\\') || (c == '%')) {
            return false;
        }
    }
    return true;
}

// the launcher of the program aProgram, its icon at aIconPath (its path, not its name : the desktop would not see a
// new name at once), known by the windows named like its id
inline std::string getEntryText(const Entry& aEntry, const std::string& aProgram, const std::string& aIconPath) {
    std::string res = "[Desktop Entry]\nType=Application\n";
    res += "Name=" + aEntry.name + "\n";
    if (!aEntry.comment.empty()) {
        res += "Comment=" + aEntry.comment + "\n";
    }
    res += "Exec=\"" + aProgram + "\"\n";
    res += "Icon=" + aIconPath + "\n";
    res += "Terminal=false\n";
    if (!aEntry.categories.empty()) {
        res += "Categories=" + aEntry.categories + "\n";
    }
    res += "StartupWMClass=" + aEntry.id + "\n";
    if (aEntry.prefersNonDefaultGpu) {
        res += "PrefersNonDefaultGPU=true\n";
    }
    return res;
}

#ifdef LINUX_OS

namespace internal {

inline bool isFile(const std::string& aPath) {
    struct stat infos {};
    return (stat(aPath.c_str(), &infos) == 0) && S_ISREG(infos.st_mode);
}

inline bool readText(const std::string& aPath, std::string& aoText) {
    std::ifstream file(aPath, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    std::stringstream ss;
    ss << file.rdbuf();
    aoText = ss.str();
    return true;
}

// each folder of the path of a file made, by the system, no shell
inline bool makeFoldersOf(const std::string& aFilePath) {
    for (size_t pos = aFilePath.find('/', 1U); pos != std::string::npos; pos = aFilePath.find('/', pos + 1U)) {
        const auto folder = aFilePath.substr(0U, pos);
        if ((mkdir(folder.c_str(), 0755) != 0) && (errno != EEXIST)) {
            return false;
        }
    }
    return true;
}

// the lines of a launcher but the ones that name the program and the icon : what tells a launcher the app made
inline std::string getCommonLines(const std::string& aText) {
    std::stringstream ss(aText);
    std::string line;
    std::string res;
    while (std::getline(ss, line)) {
        if ((line.compare(0U, 5U, "Exec=") != 0) && (line.compare(0U, 5U, "Icon=") != 0)) {
            res += line + "\n";
        }
    }
    return res;
}

}  // namespace internal

// a text written to a file when it is not already there ; aoWritten says whether it was. false : it could not be
inline bool writeIfChanged(const std::string& aPath, const std::string& aText, bool& aoWritten) {
    aoWritten = false;
    std::string had;
    if (internal::readText(aPath, had) && (had == aText)) {
        return true;
    }
    if (!internal::makeFoldersOf(aPath)) {
        return false;
    }
    std::ofstream file(aPath, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        return false;
    }
    file << aText;
    aoWritten = static_cast<bool>(file);
    return aoWritten;
}

// the program running, by its full path ; empty when the system does not say it
inline std::string getCurrentProgram() {
    char buffer[PATH_MAX + 1] = {};
    const auto length = readlink("/proc/self/exe", buffer, PATH_MAX);
    return (length > 0) ? std::string(buffer, static_cast<size_t>(length)) : std::string();
}

// the launcher and the icon of the app put in the user data of aPlaces for the program aProgram, or the one the app
// made removed when a launcher of its id is installed for everyone. empty : done ; else what failed
inline std::string install(const Entry& aEntry, const std::string& aProgram, const Places& aPlaces) {
    if (!isIdUsable(aEntry.id)) {
        return "the id \"" + aEntry.id + "\" names no file : letters, digits, '.', '_', '-'";
    }
    if (aPlaces.userData.empty()) {
        return "no folder of the user (neither XDG_DATA_HOME nor HOME)";
    }
    const auto entryPath = getEntryPathIn(aPlaces.userData, aEntry);
    const auto iconPath = getIconPathIn(aPlaces.userData, aEntry);
    for (const auto& dir : aPlaces.systemData) {
        if (!internal::isFile(getEntryPathIn(dir, aEntry))) {
            continue;
        }
        // installed for everyone : the one of the user would hide it, only what the app made goes
        std::string had;
        if (internal::readText(entryPath, had) && (internal::getCommonLines(had) == internal::getCommonLines(getEntryText(aEntry, std::string(), std::string())))) {
            std::remove(entryPath.c_str());
            std::remove(iconPath.c_str());
        }
        return std::string();
    }
    if (aProgram.empty() || (!isTextPlain(aProgram))) {
        return "the program \"" + aProgram + "\" cannot be said in a launcher";
    }
    if (!isTextPlain(iconPath)) {
        return "the icon \"" + iconPath + "\" cannot be said in a launcher";
    }
    for (const auto* pText : {&aEntry.name, &aEntry.comment, &aEntry.categories}) {
        if (!isTextPlain(*pText)) {
            return "\"" + *pText + "\" cannot be said in a launcher";
        }
    }
    auto written = false;
    if (!writeIfChanged(iconPath, aEntry.iconSvg, written)) {
        return "the icon " + iconPath + " is not written";
    }
    if (!writeIfChanged(entryPath, getEntryText(aEntry, aProgram, iconPath), written)) {
        return "the launcher " + entryPath + " is not written";
    }
    return std::string();
}

#else  // LINUX_OS

// no freedesktop launcher out of linux : nothing to do
inline std::string install(const Entry& /*aEntry*/, const std::string& /*aProgram*/, const Places& /*aPlaces*/) {
    return std::string();
}

#endif  // LINUX_OS

}  // namespace desktop
}  // namespace ez
