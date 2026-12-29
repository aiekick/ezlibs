#include <TestEzCmdProcessor.h>
#include <TestEzClass.h>
#include <TestEzGraph.h>
#include <TestEzFdGraph.h>
#include <TestEzXml.h>
#include <TestEzStr.h>
#include <TestEzVariant.h>
#include <TestEzEmbed.h>
#include <TestEzStackString.h>
#include <TestEzCnt.h>
#include <TestEzFigFont.h>
#include <TestEzSha.h>
#include <TestEzLog.h>
#include <TestEzSingleton.h>
#include <TestEzSqlite.h>
#include <TestEzScreen.h>
#include <TestEzHwm.h>
#include <TestEzTemplater.h>
#include <TestEzExpected.h>
#include <TestEzPlugin.h>
#include <TestEzProcess.h>
#include <TestEzWindowsMacros.h>
#ifdef TESTING_WIP
#include <TestEzQrCode.h>
#endif

#include <ezlibs/ezLog.hpp>

#define IfTestCollectionExist(v)             \
    if (vTest.find(#v) != std::string::npos) \
    return v(vTest)

bool TestMisc(const std::string& vTest) {
    IfTestCollectionExist(TestEzCmdProcessor);
    else IfTestCollectionExist(TestEzClass);
    else IfTestCollectionExist(TestEzFdGraph);
    else IfTestCollectionExist(TestEzGraph);
    else IfTestCollectionExist(TestEzXml);
    else IfTestCollectionExist(TestEzStr);
    else IfTestCollectionExist(TestEzVariant);
    else IfTestCollectionExist(TestEzEmbed);
    else IfTestCollectionExist(TestEzStackString);
    else IfTestCollectionExist(TestEzCnt);
    else IfTestCollectionExist(TestEzFigFont);
    else IfTestCollectionExist(TestEzSha);
    else IfTestCollectionExist(TestEzLog);
    else IfTestCollectionExist(TestEzSingleton);
    else IfTestCollectionExist(TestEzSqlite);
    else IfTestCollectionExist(TestEzScreen);
    else IfTestCollectionExist(TestEzHwm);
    else IfTestCollectionExist(TestEzTemplater);
    else IfTestCollectionExist(TestEzExpected);
    else IfTestCollectionExist(TestEzPlugin);
    else IfTestCollectionExist(TestEzProcess);
    else IfTestCollectionExist(TestEzWindowsMacros);
#ifdef TESTING_WIP
    else IfTestCollectionExist(TestEzQrCode);
#endif
    return false;
}

////////////////////////////////////////////////////////////////////////////
//// ENTRY POINT ///////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

int main(int argc, char** argv) {
    ez::Log::initSingleton();
    if (argc > 1) {
        printf("Exec test : %s\n", argv[1]);
        return TestMisc(argv[1]) ? 0 : 1;
    }
    // User testing
    return TestMisc("TestEzCmdProcessor_Basis") ? 0 : 1;
}
