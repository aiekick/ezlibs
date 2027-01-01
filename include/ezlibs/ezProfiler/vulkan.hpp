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

// The zones of a vulkan queue (gpu.hpp says how to write them). No header of vulkan is
// asked for : the handles are the ones of the app, the functions come from its loader.
// The device is created with :
// - the feature hostQueryReset, of Vulkan 1.2 or VK_EXT_host_query_reset ;
// - the extension VK_KHR_calibrated_timestamps, or VK_EXT_calibrated_timestamps.
//
//   ez::profiler::VkTrackInfo info;
//   info.pDevice = device;
//   info.timestampPeriod = properties.limits.timestampPeriod;           // VkPhysicalDeviceProperties
//   info.timestampValidBits = families[queueFamily].timestampValidBits;  // VkQueueFamilyProperties
//   std::string error;
//   auto pTrack = ez::profiler::VkTrack::create(
//       "gpu", info, [device](const char* apName) { return vkGetDeviceProcAddr(device, apName); }, ez::profiler::Profiler::ref(), &error);
//   ...
//   vkBeginCommandBuffer(commandBuffer, &beginInfo);
//   pTrack->setCommandBuffer(commandBuffer);  // the zones are written there from now on
//   ...
//   pTrack->setCommandBuffer(nullptr);
//   vkEndCommandBuffer(commandBuffer);
//   vkQueueSubmit(...);
//   EZ_PROFILER_GPU_RESOLVE();
//   ...
//   pTrack.reset();  // the gpu is done with its command buffers, the device is still there
//
// A track is what one thread writes for one queue, in the order of its submissions. Another
// thread, or another queue, has its own.

#include "gpu.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#if defined(_WIN32)
#define EZ_PROFILER_VK_CALL __stdcall
#else
#define EZ_PROFILER_VK_CALL
#endif

namespace ez {
namespace profiler {

// What the app knows of its queue.
struct VkTrackInfo {
    void* pDevice{nullptr};         // VkDevice
    float timestampPeriod{};        // VkPhysicalDeviceLimits : the nanoseconds of a tick
    uint32_t timestampValidBits{};  // VkQueueFamilyProperties, 0 = this queue measures no time
};

class VkTrack : public GpuTrack {
private:
    enum VkEnum : int32_t {
        VkEnum_Success = 0,
        VkEnum_QueryTypeTimestamp = 2,
        VkEnum_StructureTypeQueryPoolCreateInfo = 11,
        VkEnum_TimeDomainDevice = 0,
        VkEnum_StructureTypeCalibratedTimestampInfo = 1000184000
    };
    enum VkFlag : uint32_t {
        VkFlag_QueryResult64 = 0x1U,
        VkFlag_QueryResultWithAvailability = 0x4U,
        VkFlag_PipelineStageBottomOfPipe = 0x2000U
    };
    typedef uint64_t QueryPool;  // a VkQueryPool is a pointer or 64 bits, by the processor : the same argument
    struct QueryPoolCreateInfo {
        int32_t sType;
        const void* pNext;
        uint32_t flags;
        int32_t queryType;
        uint32_t queryCount;
        uint32_t pipelineStatistics;
    };
    struct CalibratedTimestampInfo {
        int32_t sType;
        const void* pNext;
        int32_t timeDomain;
    };
    struct Functions {  // a void* is a handle, or one of the structures above
        void(EZ_PROFILER_VK_CALL* pCmdWriteTimestamp)(void*, uint32_t, QueryPool, uint32_t){nullptr};
        int32_t(EZ_PROFILER_VK_CALL* pCreateQueryPool)(void*, const void*, const void*, QueryPool*){nullptr};
        void(EZ_PROFILER_VK_CALL* pDestroyQueryPool)(void*, QueryPool, const void*){nullptr};
        int32_t(EZ_PROFILER_VK_CALL* pGetCalibratedTimestamps)(void*, uint32_t, const void*, uint64_t*, uint64_t*){nullptr};
        int32_t(EZ_PROFILER_VK_CALL* pGetQueryPoolResults)(void*, QueryPool, uint32_t, uint32_t, size_t, void*, uint64_t, uint32_t){nullptr};
        void(EZ_PROFILER_VK_CALL* pResetQueryPool)(void*, QueryPool, uint32_t, uint32_t){nullptr};
    };

private:
    const Functions m_functions;
    const VkTrackInfo m_info;
    QueryPool m_pool{};
    void* m_pCommandBuffer{nullptr};
    // --- the counter of the gpu, followed through its turns ---
    uint64_t m_lastTicks{};
    int64_t m_tickCount{};  // from the first time read
    bool m_ticksKnown{false};

public:
    // Its track becomes the current one of the thread. aLoader(name) gives the address of a
    // function of the device. null : this queue is not measured, apoError says why.
    template <typename TLoader>
    static std::unique_ptr<VkTrack> create(const std::string& aName, const VkTrackInfo& aInfo, TLoader aLoader, Profiler& aProfiler = Profiler::ref(),
        std::string* apoError = nullptr) {
        std::unique_ptr<VkTrack> pTrack;
        if ((aInfo.timestampValidBits == 0U) || !(aInfo.timestampPeriod > 0.0f)) {
            m_setError(apoError, "this queue has no timestamp");
            return pTrack;
        }
        Functions functions;
        const char* const pMissing = m_load(functions, aLoader);
        if (pMissing != nullptr) {
            m_setError(apoError, std::string("no ") + pMissing);
            return pTrack;
        }
        pTrack.reset(new VkTrack(aProfiler, aName, aInfo, functions));
        if (!pTrack->m_createPool()) {
            m_setError(apoError, "the query pool is refused");
            pTrack.reset();
            return pTrack;
        }
        setCurrent(pTrack.get());
        return pTrack;
    }

public:
    // The gpu is done with all that was written. The current track of the thread reads its
    // last times first.
    ~VkTrack() override {
        if (m_pool == 0U) {
            return;
        }
        if (getCurrent() == this) {
            finish();
        }
        m_functions.pDestroyQueryPool(m_info.pDevice, m_pool, nullptr);
    }
    // Where the zones are written, a VkCommandBuffer that is recording. null = nowhere, a zone
    // is nothing then. To say at each command buffer, null before the end of its recording.
    // A command buffer is sent once, a zone may begin in one and end in the next one.
    void setCommandBuffer(void* apCommandBuffer) {
        m_pCommandBuffer = apCommandBuffer;
    }

protected:
    bool m_canWrite() const override {
        return m_pCommandBuffer != nullptr;
    }
    // Cleared by the cpu : until the gpu writes it, it is never read as the time of its last use.
    void m_writeTimer(size_t aTimerIdx) override {
        const auto query = static_cast<uint32_t>(aTimerIdx);
        m_functions.pResetQueryPool(m_info.pDevice, m_pool, query, 1U);
        m_functions.pCmdWriteTimestamp(m_pCommandBuffer, VkFlag_PipelineStageBottomOfPipe, m_pool, query);
    }
    // Looked at from time to time : vulkan would wait for ever for commands that were never sent.
    bool m_readTimer(size_t aTimerIdx, bool aWait, uint64_t& aoTime) override {
        const auto pause = std::chrono::microseconds(50);
        const auto query = static_cast<uint32_t>(aTimerIdx);
        const auto start = std::chrono::steady_clock::now();
        const auto maxWait = std::chrono::nanoseconds(m_getMaxWait());
        while (!m_readQuery(query, aoTime)) {
            if (!aWait || ((std::chrono::steady_clock::now() - start) > maxWait)) {
                return false;
            }
            std::this_thread::sleep_for(pause);
        }
        return true;
    }
    bool m_readClocks(uint64_t& aoCpuTime, uint64_t& aoGpuTime) override {
        uint64_t ticks = 0U;
        const bool matched = m_matchClocks(
            [this](uint64_t& aoTicks) {
                CalibratedTimestampInfo info = {VkEnum_StructureTypeCalibratedTimestampInfo, nullptr, VkEnum_TimeDomainDevice};
                uint64_t deviation = 0U;
                return m_functions.pGetCalibratedTimestamps(m_info.pDevice, 1U, &info, &aoTicks, &deviation) == VkEnum_Success;
            },
            aoCpuTime,
            ticks);
        if (matched) {
            aoGpuTime = m_toNanoseconds(ticks);
        }
        return matched;
    }

private:
    VkTrack(Profiler& aProfiler, const std::string& aName, const VkTrackInfo& aInfo, const Functions& aFunctions)
        : GpuTrack(aProfiler, aName), m_functions(aFunctions), m_info(aInfo) {}

    bool m_createPool() {
        QueryPoolCreateInfo info = {};
        info.sType = VkEnum_StructureTypeQueryPoolCreateInfo;
        info.queryType = VkEnum_QueryTypeTimestamp;
        info.queryCount = static_cast<uint32_t>(m_getTimerCount());
        return (m_functions.pCreateQueryPool(m_info.pDevice, &info, nullptr, &m_pool) == VkEnum_Success) && (m_pool != 0U);
    }
    bool m_readQuery(uint32_t aQuery, uint64_t& aoTime) {
        uint64_t values[2] = {0U, 0U};  // the ticks, then if they are there
        const auto result = m_functions.pGetQueryPoolResults(m_info.pDevice, m_pool, aQuery, 1U, sizeof(values), values, sizeof(values),
            VkFlag_QueryResult64 | VkFlag_QueryResultWithAvailability);
        if ((result != VkEnum_Success) || (values[1] == 0U)) {
            return false;
        }
        aoTime = m_toNanoseconds(values[0]);
        return true;
    }
    // From the first time read, it wraps when before it. The counter starts again from zero
    // past its valid bits : two times less than half a turn apart are told in their order.
    uint64_t m_toNanoseconds(uint64_t aTicks) {
        if (!m_ticksKnown) {
            m_ticksKnown = true;
            m_lastTicks = aTicks;
        }
        const auto unusedBits = 64U - ((m_info.timestampValidBits < 64U) ? m_info.timestampValidBits : 64U);
        const auto forward = ((aTicks - m_lastTicks) << unusedBits) >> unusedBits;
        const auto backward = ((m_lastTicks - aTicks) << unusedBits) >> unusedBits;
        m_tickCount += (forward <= backward) ? static_cast<int64_t>(forward) : -static_cast<int64_t>(backward);
        m_lastTicks = aTicks;
        return static_cast<uint64_t>(static_cast<int64_t>(static_cast<double>(m_tickCount) * static_cast<double>(m_info.timestampPeriod)));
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
    // What is missing, null = all are there.
    template <typename TLoader>
    static const char* m_load(Functions& aoFunctions, TLoader& aLoader) {
        const char* pName = nullptr;
        const bool loaded = m_loadOne(aoFunctions.pCmdWriteTimestamp, aLoader, pName = "vkCmdWriteTimestamp") &&
            m_loadOne(aoFunctions.pCreateQueryPool, aLoader, pName = "vkCreateQueryPool") &&
            m_loadOne(aoFunctions.pDestroyQueryPool, aLoader, pName = "vkDestroyQueryPool") &&
            m_loadOne(aoFunctions.pGetQueryPoolResults, aLoader, pName = "vkGetQueryPoolResults");
        if (!loaded) {
            return pName;
        }
        if (!m_loadOne(aoFunctions.pResetQueryPool, aLoader, "vkResetQueryPool") &&
            !m_loadOne(aoFunctions.pResetQueryPool, aLoader, "vkResetQueryPoolEXT")) {
            return "vkResetQueryPool, Vulkan 1.2 or VK_EXT_host_query_reset is needed, with its feature hostQueryReset";
        }
        if (!m_loadOne(aoFunctions.pGetCalibratedTimestamps, aLoader, "vkGetCalibratedTimestampsKHR") &&
            !m_loadOne(aoFunctions.pGetCalibratedTimestamps, aLoader, "vkGetCalibratedTimestampsEXT")) {
            return "vkGetCalibratedTimestampsKHR, the extension VK_KHR_calibrated_timestamps or VK_EXT_calibrated_timestamps is needed";
        }
        return nullptr;
    }
};

}  // namespace profiler
}  // namespace ez
