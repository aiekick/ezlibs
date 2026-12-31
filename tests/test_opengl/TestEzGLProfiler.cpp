#include "TestEzGLProfiler.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezProfiler/opengl.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

// A hidden window with its context, that may share the objects of another one.
class ProfiledContext {
private:
    GLFWwindow* mp_window{nullptr};

public:
    explicit ProfiledContext(const ProfiledContext* apShared = nullptr) {
        if (glfwInit() == 0) {
            return;
        }
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        mp_window = glfwCreateWindow(64, 64, "test", nullptr, (apShared != nullptr) ? apShared->mp_window : nullptr);
    }
    ~ProfiledContext() {
        if (mp_window != nullptr) {
            glfwDestroyWindow(mp_window);
        }
    }
    ProfiledContext(const ProfiledContext&) = delete;
    ProfiledContext& operator=(const ProfiledContext&) = delete;
    bool makeCurrent() {
        glfwMakeContextCurrent(mp_window);
        return (mp_window != nullptr) && (gladLoadGL() != 0);
    }
    void swap() {
        glfwSwapBuffers(mp_window);
    }
};

class ProfilerOfTest {
public:
    ez::profiler::Profiler profiler;
    ProfilerOfTest() {
        ez::profiler::Profiler::setCurrent(&profiler);
        profiler.setActive(true);
    }
    ~ProfilerOfTest() {
        ez::profiler::Profiler::setCurrent(nullptr);
    }
};

static uint64_t now() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

static const ez::profiler::Track* findGpuTrack(const ez::profiler::Profiler& aProfiler, const std::string& aName) {
    for (const auto& track : aProfiler.getTracks()) {
        if ((track.kind == ez::profiler::TrackKind_Gpu) && (track.name == aName)) {
            return &track;
        }
    }
    return nullptr;
}

// Work the gpu can not skip : a texture filled again and again, each time from the one before.
class GpuWork {
private:
    GLuint m_textures[2] = {};
    GLuint m_fbos[2] = {};
    GLsizei m_size{};

public:
    explicit GpuWork(GLsizei aSize) : m_size(aSize) {
        glGenTextures(2, m_textures);
        glGenFramebuffers(2, m_fbos);
        for (int32_t idx = 0; idx < 2; ++idx) {
            glBindTexture(GL_TEXTURE_2D, m_textures[idx]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, aSize, aSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glBindFramebuffer(GL_FRAMEBUFFER, m_fbos[idx]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_textures[idx], 0);
            glClearColor(0.2F, 0.4F, 0.6F, 1.0F);
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    ~GpuWork() {
        glDeleteFramebuffers(2, m_fbos);
        glDeleteTextures(2, m_textures);
    }
    GpuWork(const GpuWork&) = delete;
    GpuWork& operator=(const GpuWork&) = delete;
    void run(int32_t aCount) {
        for (int32_t idx = 0; idx < aCount; ++idx) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, m_fbos[idx & 1]);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_fbos[(idx + 1) & 1]);
            glBlitFramebuffer(0, 0, m_size, m_size, m_size, m_size, 0, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        }
    }
    GLuint getTexture() const {
        return m_textures[0];
    }
};

// a context without the timers is told by its first missing function, and gives no track
bool TestEzGL_Profiler_MissingFunction() {
    ProfilerOfTest inUse;
    std::string error;
    const auto loader = [](const char* apName) -> void* {
        static int32_t s_any = 0;
        return (std::string(apName) == "glQueryCounter") ? nullptr : static_cast<void*>(&s_any);
    };
    const auto pTrack = ez::profiler::GlTrack::create("gpu", loader, inUse.profiler, &error);
    CTEST_ASSERT(pTrack == nullptr);
    CTEST_ASSERT(error.find("glQueryCounter") != std::string::npos);
    CTEST_ASSERT(ez::profiler::GpuTrack::getCurrent() == nullptr);
    inUse.profiler.collect();
    CTEST_ASSERT(inUse.profiler.getTracks().empty());
    return true;
}

// the zones of a context say how long the commands took, on the clock of the cpu
bool TestEzGL_Profiler_Zones() {
    ProfiledContext context;
    CTEST_ASSERT(context.makeCurrent());
    ProfilerOfTest inUse;
    std::string error;
    auto pTrack = ez::profiler::GlTrack::create("gpu", glfwGetProcAddress, inUse.profiler, &error);
    CTEST_ASSERT_MESSAGE(pTrack != nullptr, error.c_str());
    GpuWork work(1024);
    glFinish();
    const auto start = now();
    {
        EZ_PROFILER_GPU_SCOPE("test", "root");
        {
            EZ_PROFILER_GPU_SCOPE("test", "short");
            work.run(1);
        }
        {
            EZ_PROFILER_GPU_SCOPE("test", "long");
            work.run(64);
        }
    }
    pTrack->finish();
    const auto end = now();
    CTEST_ASSERT(glGetError() == GL_NO_ERROR);
    inUse.profiler.collect();
    const auto* pFound = findGpuTrack(inUse.profiler, "gpu");
    CTEST_ASSERT((pFound != nullptr) && (pFound->trees.size() == 1U) && (pFound->trees[0].zones.size() == 3U));
    const auto& zones = pFound->trees[0].zones;
    CTEST_ASSERT((zones[1].pLabel->name == "short") && (zones[2].pLabel->name == "long"));
    CTEST_ASSERT(zones[2].getDuration() > zones[1].getDuration());
    CTEST_ASSERT(zones[0].getDuration() >= (zones[1].getDuration() + zones[2].getDuration()));
    const uint64_t margin = 2000000U;  // what the matching of two clocks can miss
    CTEST_ASSERT((zones[0].begin + margin) >= start);
    CTEST_ASSERT(zones[0].end <= (end + margin));
    return true;
}

// frame after frame without ever waiting, each one ends with its times
bool TestEzGL_Profiler_Frames() {
    ProfiledContext context;
    CTEST_ASSERT(context.makeCurrent());
    ProfilerOfTest inUse;
    auto& profiler = inUse.profiler;
    auto pTrack = ez::profiler::GlTrack::create("gpu", glfwGetProcAddress, profiler);
    CTEST_ASSERT(pTrack != nullptr);
    {
        GpuWork work(256);
        for (int32_t frameIdx = 0; frameIdx < 60; ++frameIdx) {
            {
                EZ_PROFILER_FRAME("test", "frame");
                EZ_PROFILER_GPU_SCOPE("test", "gpu frame");
                work.run(4);
            }
            context.swap();
            EZ_PROFILER_GPU_RESOLVE();
            profiler.collect();
            const auto complete = profiler.getLastCompleteFrame();
            const auto last = profiler.getFrames().back().number;
            CTEST_ASSERT((complete <= last) && ((last - complete) <= profiler.getSettings().maxGpuDelay));
        }
        pTrack->finish();
    }
    CTEST_ASSERT(glGetError() == GL_NO_ERROR);
    profiler.collect();
    CTEST_ASSERT(profiler.getLastCompleteFrame() == 60U);
    const auto* pFound = findGpuTrack(profiler, "gpu");
    CTEST_ASSERT((pFound->trees.size() == 60U) && (pFound->droppedZones == 0U));
    for (uint64_t frame = 1U; frame <= 60U; ++frame) {
        CTEST_ASSERT(pFound->getTreesOfFrame(frame).size() == 1U);
    }
    return true;
}

// two contexts that share their textures, each on its thread : a track each, with its own
// zones and nothing of the other
bool TestEzGL_Profiler_SharedContexts() {
    ProfiledContext mainContext;
    ProfiledContext workerContext(&mainContext);
    CTEST_ASSERT(mainContext.makeCurrent());
    ProfilerOfTest inUse;
    auto& profiler = inUse.profiler;
    auto pTrack = ez::profiler::GlTrack::create("gpu main", glfwGetProcAddress, profiler);
    CTEST_ASSERT(pTrack != nullptr);
    GpuWork mainWork(256);
    const GLuint sharedTexture = mainWork.getTexture();
    glFinish();
    bool shared = false;
    bool workerDone = false;
    std::thread worker([&]() {
        if (workerContext.makeCurrent()) {
            shared = (glIsTexture(sharedTexture) == GL_TRUE);
            auto pWorkerTrack = ez::profiler::GlTrack::create("gpu worker", glfwGetProcAddress, profiler);
            if (pWorkerTrack != nullptr) {
                GpuWork work(256);
                for (int32_t jobIdx = 0; jobIdx < 30; ++jobIdx) {
                    {
                        EZ_PROFILER_GPU_SCOPE("test", "job");
                        work.run(4);
                    }
                    pWorkerTrack->finish();
                }
                workerDone = (glGetError() == GL_NO_ERROR);
            }
        }
        glfwMakeContextCurrent(nullptr);
    });
    for (int32_t frameIdx = 0; frameIdx < 30; ++frameIdx) {
        {
            EZ_PROFILER_GPU_SCOPE("test", "render");
            mainWork.run(4);
        }
        pTrack->resolve();
    }
    worker.join();
    pTrack->finish();
    profiler.collect();
    CTEST_ASSERT(shared && workerDone);
    CTEST_ASSERT(glGetError() == GL_NO_ERROR);
    const auto* pMain = findGpuTrack(profiler, "gpu main");
    const auto* pWorker = findGpuTrack(profiler, "gpu worker");
    CTEST_ASSERT((pMain != nullptr) && (pWorker != nullptr));
    CTEST_ASSERT((pMain->trees.size() == 30U) && (pWorker->trees.size() == 30U));
    CTEST_ASSERT(pMain->alive && !pWorker->alive);
    for (size_t idx = 0U; idx < 30U; ++idx) {
        CTEST_ASSERT(pMain->trees[idx].zones[0].pLabel->name == "render");
        CTEST_ASSERT(pWorker->trees[idx].zones[0].pLabel->name == "job");
    }
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

bool TestEzGL_Profiler(const std::string& vTest) {
    IfTestExist(TestEzGL_Profiler_MissingFunction);
    else IfTestExist(TestEzGL_Profiler_Zones);
    else IfTestExist(TestEzGL_Profiler_Frames);
    else IfTestExist(TestEzGL_Profiler_SharedContexts);
    return false;
}
