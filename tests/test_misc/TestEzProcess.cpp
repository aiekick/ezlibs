#include "TestEzProcess.h"
#include <ezlibs/ezProcess.hpp>
#include <ezlibs/ezCTest.hpp>

#ifdef EZ_PROCESS_AVAILABLE
#include <poll.h>
#include <cstdio>
#include <fstream>
#include <iterator>
#endif

////////////////////////////////////////////////////////////////////////////
//// Test fixtures /////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#ifdef EZ_PROCESS_AVAILABLE

namespace {

const size_t kFixtureLine{1024};
const int kFixturePatience{10000};  // milliseconds : only a failure waits that long

// what it says until that many lines, or its end. true : it may say more
bool fixtureRead(ez::Process& aoProcess, size_t aCount, std::vector<std::string>& aoLines) {
    bool more = true;
    while (more && (aoLines.size() < aCount)) {
        pollfd end{aoProcess.getOutput(), POLLIN, 0};
        if (poll(&end, 1, kFixturePatience) <= 0) {
            return false;
        }
        more = aoProcess.readLines(aoLines);
    }
    return more;
}

// what a program that nobody waits for wrote in a file, once there is that much
std::string fixtureReadFile(const std::string& aFile, size_t aSize) {
    std::string text;
    for (int left = kFixturePatience; (left > 0) && (text.size() < aSize); left -= 10) {
        poll(nullptr, 0, 10);
        std::ifstream file(aFile);
        text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
    std::remove(aFile.c_str());
    return text;
}

}  // namespace

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzProcess_ItAnswersEachLine() {
    ez::Process process(kFixtureLine);
    std::string reason;
    CTEST_ASSERT_MESSAGE(process.start({"cat"}, reason), reason);
    std::vector<std::string> lines;
    CTEST_ASSERT(process.isStarted() && process.readLines(lines) && lines.empty());  // nothing yet, and it does not wait
    CTEST_ASSERT(process.writeLine("one") && process.writeLine("") && process.writeLine("two"));
    CTEST_ASSERT(fixtureRead(process, 3, lines));
    CTEST_ASSERT((lines == std::vector<std::string>{"one", "", "two"}));
    process.stop();
    CTEST_ASSERT(!process.isStarted() && (process.getOutput() < 0));
    return true;
}

bool TestEzProcess_ALineComesWhole() {
    ez::Process process(kFixtureLine);
    std::string reason;
    CTEST_ASSERT_MESSAGE(process.start({"sh", "-c", "printf 'one\\ntw'; sleep 0.2; printf 'o\\n'"}, reason), reason);
    std::vector<std::string> lines;
    fixtureRead(process, 2, lines);
    CTEST_ASSERT((lines == std::vector<std::string>{"one", "two"}));
    return true;
}

// what it is given comes as it is : no shell reads it
bool TestEzProcess_NothingIsInterpreted() {
    ez::Process process(kFixtureLine);
    std::string reason;
    CTEST_ASSERT_MESSAGE(process.start({"printf", "%s\\n", "$HOME; a b", "\"*\""}, reason), reason);
    std::vector<std::string> lines;
    fixtureRead(process, 2, lines);
    CTEST_ASSERT((lines == std::vector<std::string>{"$HOME; a b", "\"*\""}));
    return true;
}

bool TestEzProcess_ItsEndIsKnown() {
    std::signal(SIGPIPE, SIG_IGN);
    ez::Process process(kFixtureLine);
    std::string reason;
    CTEST_ASSERT_MESSAGE(process.start({"sh", "-c", "echo last"}, reason), reason);
    std::vector<std::string> lines;
    CTEST_ASSERT(!fixtureRead(process, 2, lines));
    CTEST_ASSERT((lines == std::vector<std::string>{"last"}));  // what it said before is not lost
    CTEST_ASSERT(!process.writeLine("too late"));
    return true;
}

// ignored by us, SIGPIPE still ends it
bool TestEzProcess_TheProgramGetsSigpipeBack() {
    std::signal(SIGPIPE, SIG_IGN);
    ez::Process process(kFixtureLine);
    std::string reason;
    CTEST_ASSERT_MESSAGE(process.start({"sh", "-c", "kill -PIPE $$; echo ignored"}, reason), reason);
    std::vector<std::string> lines;
    CTEST_ASSERT(!fixtureRead(process, 1, lines) && lines.empty());
    return true;
}

bool TestEzProcess_AnEndlessLineIsItsEnd() {
    ez::Process process(kFixtureLine);
    std::string reason;
    CTEST_ASSERT_MESSAGE(process.start({"sh", "-c", "head -c 100000 /dev/zero; cat"}, reason), reason);
    std::vector<std::string> lines;
    CTEST_ASSERT(!fixtureRead(process, 1, lines) && lines.empty());
    return true;
}

bool TestEzProcess_AProgramThatIsNotThere() {
    ez::Process process(kFixtureLine);
    std::string reason;
    CTEST_ASSERT(!process.start({"/no/such/program"}, reason) && !process.isStarted());
    CTEST_ASSERT_MESSAGE(reason.find("/no/such/program") != std::string::npos, reason);
    CTEST_ASSERT(!process.start({}, reason));
    std::vector<std::string> lines;
    CTEST_ASSERT(!process.readLines(lines) && !process.writeLine("one"));
    return true;
}

// it is not ours to wait for, and has nothing to read
bool TestEzProcess_OneStartedAloneGoesOnWithoutUs() {
    std::signal(SIGPIPE, SIG_IGN);
    const std::string file = "TestEzProcess_alone_" + std::to_string(getpid()) + ".txt";
    std::string reason;
    // it goes on once its input ended ; ignored by us, SIGPIPE still ends what it starts
    const std::string script =
        "printf '%s ' \"$2\" > \"$1\"; cat >> \"$1\"; sh -c 'kill -PIPE $$; echo ignored' >> \"$1\"; echo end >> \"$1\"";
    CTEST_ASSERT_MESSAGE(ez::Process::startAlone({"sh", "-c", script, "sh", file, "$HOME; a b"}, reason), reason);
    CTEST_ASSERT((waitpid(-1, nullptr, WNOHANG) < 0) && (errno == ECHILD));
    const std::string expected = "$HOME; a b end\n";
    const std::string text = fixtureReadFile(file, expected.size());
    CTEST_ASSERT_MESSAGE(text == expected, text);
    return true;
}

bool TestEzProcess_OneThatCanNotStartAlone() {
    std::string reason;
    CTEST_ASSERT(!ez::Process::startAlone({"/no/such/program", "one"}, reason));
    CTEST_ASSERT_MESSAGE(reason.find("/no/such/program") != std::string::npos, reason);
    CTEST_ASSERT(!ez::Process::startAlone({}, reason));
    CTEST_ASSERT((waitpid(-1, nullptr, WNOHANG) < 0) && (errno == ECHILD));
    return true;
}

#else

bool TestEzProcess_ElsewhereItIsSaid() {
    ez::Process process;
    std::string reason;
    CTEST_ASSERT(!process.start({"cat"}, reason) && !reason.empty() && !process.isStarted());
    CTEST_ASSERT(!ez::Process::startAlone({"cat"}, reason));
    return true;
}

#endif

////////////////////////////////////////////////////////////////////////////
//// Dispatch //////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzProcess(const std::string& vTest) {
#ifdef EZ_PROCESS_AVAILABLE
    IfTestExist(TestEzProcess_ItAnswersEachLine);
    else IfTestExist(TestEzProcess_ALineComesWhole);
    else IfTestExist(TestEzProcess_NothingIsInterpreted);
    else IfTestExist(TestEzProcess_ItsEndIsKnown);
    else IfTestExist(TestEzProcess_TheProgramGetsSigpipeBack);
    else IfTestExist(TestEzProcess_AnEndlessLineIsItsEnd);
    else IfTestExist(TestEzProcess_AProgramThatIsNotThere);
    else IfTestExist(TestEzProcess_OneStartedAloneGoesOnWithoutUs);
    else IfTestExist(TestEzProcess_OneThatCanNotStartAlone);
#else
    IfTestExist(TestEzProcess_ElsewhereItIsSaid);
#endif
    return false;
}
