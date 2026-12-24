#include <ezlibs/ezCTest.hpp>
#include <TestEzBmp.h>
#ifdef TESTING_WIP
#include <TestEzGif.h>
#include <TestEzPng.h>
#endif
#include <TestEzJson.h>
#include <TestEzBase64.h>
#include <TestEzFile.h>
#include <TestEzBinBuf.h>
#include <TestEzVdbWriter.h>
#include <TestEzVoxWriter.h>
#include <TestEzXmlConfig.h>
#include <TestEzFileWatcher.h>

#include <string>

#include <ezlibs/ezLog.hpp>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestFile(const std::string& vTest) {
    IfTestCollectionExist(TestEzBmp);
#ifdef TESTING_WIP
    else IfTestCollectionExist(TestEzGif);
    else IfTestCollectionExist(TestEzPng);
#endif
    else IfTestCollectionExist(TestEzJson);
    else IfTestCollectionExist(TestEzBase64);
    else IfTestCollectionExist(TestEzBinBuf);
    else IfTestCollectionExist(TestEzVdbWriter);
    else IfTestCollectionExist(TestEzVoxWriter);
    else IfTestCollectionExist(TestEzXmlConfig);
    else IfTestCollectionExist(TestEzFileWatcher);
    else IfTestCollectionExist(TestEzFile);
    return false;
}

////////////////////////////////////////////////////////////////////////////
//// ENTRY POINT ///////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

int main(int argc, char** argv) {
    ez::Log::initSingleton();
    if (argc > 1) {
        printf("Exec test : %s\n", argv[1]);
        return TestFile(argv[1]) ? 0 : 1;
    }
    // User testing
    return TestFile("TestEzXmlConfig_StopChildParsing") ? 0 : 1;
}
