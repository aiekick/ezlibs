#include <TestEzMesh.h>

#include <ezlibs/ezLog.hpp>

#include <cstdio>
#include <string>

#define IfTestCollectionExist(v)             \
    if (vTest.find(#v) != std::string::npos) \
    return v(vTest)

bool TestMesh(const std::string& vTest) {
    IfTestCollectionExist(TestEzMeshNumbers);
    else IfTestCollectionExist(TestEzMeshNormals);
    else IfTestCollectionExist(TestEzMeshObj);
    else IfTestCollectionExist(TestEzMeshPly);
    else IfTestCollectionExist(TestEzMeshGltf);
    return false;
}

////////////////////////////////////////////////////////////////////////////
//// ENTRY POINT ///////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

int main(int argc, char** argv) {
    ez::Log::initSingleton();
    if (argc > 1) {
        printf("Exec test : %s\n", argv[1]);
        return TestMesh(argv[1]) ? 0 : 1;
    }
    // User testing
    return TestMesh("TestEzMeshObj_Triangle") ? 0 : 1;
}
