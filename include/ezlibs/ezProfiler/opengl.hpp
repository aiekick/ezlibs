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

// ezProfiler is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// The zones of an opengl context (gpu.hpp says how to write them). It needs OpenGL 3.3,
// or GL_ARB_timer_query. No header of opengl is asked for : the functions come from the
// loader of the app, glfwGetProcAddress or any other.
//
//   // the context current, on its thread
//   std::string error;
//   auto pTrack = ez::profiler::GlTrack::create("gpu", glfwGetProcAddress, ez::profiler::Profiler::ref(), &error);
//   ...
//   pTrack.reset();  // before its context goes, while it is current
//
// The timers of a context are not seen by the ones it shares with : each context has
// its own track, made and read on its own thread.

#include "gpu.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#if defined(_WIN32)
#define EZ_PROFILER_GL_CALL __stdcall
#else
#define EZ_PROFILER_GL_CALL
#endif

namespace ez {
namespace profiler {

class GlTrack : public GpuTrack {
private:
    enum GlEnum : uint32_t {
        GlEnum_QueryCounterBits = 0x8864U,
        GlEnum_QueryResult = 0x8866U,
        GlEnum_QueryResultAvailable = 0x8867U,
        GlEnum_Timestamp = 0x8E28U
    };
    struct Functions {
        void(EZ_PROFILER_GL_CALL* pDeleteQueries)(int32_t, const uint32_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGenQueries)(int32_t, uint32_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGetInteger64v)(uint32_t, int64_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGetQueryObjectiv)(uint32_t, uint32_t, int32_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGetQueryObjectui64v)(uint32_t, uint32_t, uint64_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pGetQueryiv)(uint32_t, uint32_t, int32_t*){nullptr};
        void(EZ_PROFILER_GL_CALL* pQueryCounter)(uint32_t, uint32_t){nullptr};
    };

private:
    const Functions m_functions;
    std::vector<uint32_t> m_queries;

public:
    // For the context that is current, whose track becomes the current one of the thread.
    // aLoader(name) gives the address of a function. null : this context measures no time,
    // apoError says why.
    template <typename TLoader>
    static std::unique_ptr<GlTrack> create(
        const std::string& aName, TLoader aLoader, Profiler& aProfiler = Profiler::ref(), std::string* apoError = nullptr) {
        std::unique_ptr<GlTrack> pTrack;
        Functions functions;
        const char* const pMissing = m_load(functions, aLoader);
        if (pMissing != nullptr) {
            m_setError(apoError, std::string("no ") + pMissing + ", OpenGL 3.3 or GL_ARB_timer_query is needed");
            return pTrack;
        }
        int32_t bitCount = 0;
        functions.pGetQueryiv(GlEnum_Timestamp, GlEnum_QueryCounterBits, &bitCount);  // a loader may give a function the context has not
        if (bitCount <= 0) {
            m_setError(apoError, "this context has no timestamp");
            return pTrack;
        }
        pTrack.reset(new GlTrack(aProfiler, aName, functions));
        setCurrent(pTrack.get());
        return pTrack;
    }

public:
    // Its context current, the last times are waited for and its timers are freed.
    // Otherwise they go with the context.
    ~GlTrack() override {
        if (getCurrent() == this) {
            finish();
            m_functions.pDeleteQueries(static_cast<int32_t>(m_queries.size()), m_queries.data());
        }
    }

protected:
    void m_writeTimer(size_t aTimerIdx) override {
        m_functions.pQueryCounter(m_queries[aTimerIdx], GlEnum_Timestamp);
    }
    bool m_readTimer(size_t aTimerIdx, bool aWait, uint64_t& aoTime) override {
        const auto query = m_queries[aTimerIdx];
        if (!aWait) {
            int32_t available = 0;
            m_functions.pGetQueryObjectiv(query, GlEnum_QueryResultAvailable, &available);
            if (available == 0) {
                return false;
            }
        }
        m_functions.pGetQueryObjectui64v(query, GlEnum_QueryResult, &aoTime);
        return true;
    }
    // The time of the gpu is read between two times of the cpu : the closest pair is kept,
    // a thread put aside in between would shift all the track.
    bool m_readClocks(uint64_t& aoCpuTime, uint64_t& aoGpuTime) override {
        const int32_t tryCount = 4;
        uint64_t bestGap = UINT64_MAX;
        for (int32_t tryIdx = 0; tryIdx < tryCount; ++tryIdx) {
            int64_t gpuTime = 0;
            const auto before = m_readCpuClock();
            m_functions.pGetInteger64v(GlEnum_Timestamp, &gpuTime);
            const auto gap = m_readCpuClock() - before;
            if ((gpuTime != 0) && (gap < bestGap)) {
                bestGap = gap;
                aoCpuTime = before + (gap / 2U);
                aoGpuTime = static_cast<uint64_t>(gpuTime);
            }
        }
        return bestGap != UINT64_MAX;
    }

private:
    GlTrack(Profiler& aProfiler, const std::string& aName, const Functions& aFunctions)
        : GpuTrack(aProfiler, aName), m_functions(aFunctions), m_queries(m_getTimerCount(), 0U) {
        m_functions.pGenQueries(static_cast<int32_t>(m_queries.size()), m_queries.data());
    }

    static void m_setError(std::string* apoError, const std::string& aError) {
        if (apoError != nullptr) {
            *apoError = aError;
        }
    }
    template <typename TFunction, typename TLoader>
    static bool m_loadOne(TFunction& aoFunction, TLoader& aLoader, const char* apName) {
        aoFunction = reinterpret_cast<TFunction>(aLoader(apName));
        return aoFunction != nullptr;
    }
    // The name of the first one that is missing, null = all are there.
    template <typename TLoader>
    static const char* m_load(Functions& aoFunctions, TLoader& aLoader) {
        const char* pName = nullptr;
        const bool loaded = m_loadOne(aoFunctions.pDeleteQueries, aLoader, pName = "glDeleteQueries") &&
            m_loadOne(aoFunctions.pGenQueries, aLoader, pName = "glGenQueries") &&
            m_loadOne(aoFunctions.pGetInteger64v, aLoader, pName = "glGetInteger64v") &&
            m_loadOne(aoFunctions.pGetQueryObjectiv, aLoader, pName = "glGetQueryObjectiv") &&
            m_loadOne(aoFunctions.pGetQueryObjectui64v, aLoader, pName = "glGetQueryObjectui64v") &&
            m_loadOne(aoFunctions.pGetQueryiv, aLoader, pName = "glGetQueryiv") &&
            m_loadOne(aoFunctions.pQueryCounter, aLoader, pName = "glQueryCounter");
        return loaded ? nullptr : pName;
    }
};

}  // namespace profiler
}  // namespace ez
