#include "TestEzGLInfos.h"
#include "glContext.h"
#include <ezlibs/ezGL/ezGL.hpp>
#include <ezlibs/ezGL/checker.hpp>
#include <ezlibs/ezCTest.hpp>

// the compute is there in 4.3 or more, or by its two extensions out of a 3.x core ; one of them alone is none
bool TestEzGL_Infos_ComputeRule() {
    ez::gl::Infos infos;
    infos.majorGLVersion = 3;
    infos.minorGLVersion = 3;
    CTEST_ASSERT(!infos.hasCompute());
    infos.extentions["GL_ARB_compute_shader"] = 0;
    CTEST_ASSERT(infos.hasExtension("GL_ARB_compute_shader") && !infos.hasExtension("GL_ARB_compute"));
    CTEST_ASSERT(!infos.hasCompute());
    infos.extentions["GL_ARB_shader_storage_buffer_object"] = 1;
    CTEST_ASSERT(infos.hasCompute());
    ez::gl::Infos core;
    core.majorGLVersion = 4;
    core.minorGLVersion = 2;
    CTEST_ASSERT(!core.hasCompute());
    core.minorGLVersion = 3;
    CTEST_ASSERT(core.hasCompute());
    core.majorGLVersion = 5;
    core.minorGLVersion = 0;
    CTEST_ASSERT(core.hasCompute());
    // what opens a compute shader : #version 430 from 4.3, the version and its two extensions out of a 3.x, nothing without
    CTEST_ASSERT(core.getComputeHeader() == "#version 430 core");
    CTEST_ASSERT(infos.getComputeHeader() ==
                 "#version 330 core\n#extension GL_ARB_compute_shader : require\n#extension GL_ARB_shader_storage_buffer_object : require");
    ez::gl::Infos none;
    none.majorGLVersion = 3;
    none.minorGLVersion = 3;
    CTEST_ASSERT(none.getComputeHeader().empty());
    return true;
}

// the infos of a context read : its version, its extensions, its compute as they say, and no error left behind
bool TestEzGL_Infos_Fill() {
    CTEST_ASSERT(GLContext::initGLContext());
    while (glGetError() != GL_NO_ERROR) {
    }
    ez::gl::Infos infos;
    infos.fill();
    // a limit the context does not know leaves no error behind for the next check to blame on another call
    CTEST_ASSERT(glGetError() == GL_NO_ERROR);
    CTEST_ASSERT(infos.majorGLVersion >= 3);
    CTEST_ASSERT(!infos.driverVersion.empty());
    CTEST_ASSERT(infos.maxExtentionCount == static_cast<int>(infos.extentions.size()));
    const bool core43 = (infos.majorGLVersion > 4) || ((infos.majorGLVersion == 4) && (infos.minorGLVersion >= 3));
    CTEST_ASSERT(infos.hasCompute() == (core43 || (infos.hasExtension("GL_ARB_compute_shader") && infos.hasExtension("GL_ARB_shader_storage_buffer_object"))));
    GLContext::unitGLContext();
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzGL_Infos(const std::string& vTest) {
    IfTestExist(TestEzGL_Infos_ComputeRule);
    else IfTestExist(TestEzGL_Infos_Fill);
    return false;
}
