#include "TestEzProcess.h"
#include <ezlibs/ezProcess.hpp>
#include <ezlibs/ezCTest.hpp>

#ifdef EZ_PROCESS_AVAILABLE
#include <poll.h>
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

#else

bool TestEzProcess_ElsewhereItIsSaid() {
    ez::Process process;
    std::string reason;
    CTEST_ASSERT(!process.start({"cat"}, reason) && !reason.empty() && !process.isStarted());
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
#else
    IfTestExist(TestEzProcess_ElsewhereItIsSaid);
#endif
    return false;
}
