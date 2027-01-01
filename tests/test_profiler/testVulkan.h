#pragma once

#include <testClock.h>

#include <ezlibs/ezProfiler/vulkan.hpp>

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

// A vulkan the test drives by hand, behind the names and the types of the real one : a
// command buffer keeps its commands, they run when it is sent.
class TestVulkan {
public:
    struct Query {
        uint64_t ticks{};
        bool available{false};
        bool cleared{false};  // a query is cleared before each use
    };
    struct CommandBuffer {
        std::vector<uint32_t> queries;
    };
    struct State {
        std::vector<Query> queries;
        std::set<std::string> missing;  // the functions the loader does not have
        uint64_t ticks{};               // the counter of the gpu
        uint32_t validBits{64};
        uint32_t misuseCount{};
        uint32_t poolCount{};
        bool poolRefused{false};
    };

public:
    static State& state() {
        static State s_state;
        return s_state;
    }
    static ez::profiler::VkTrackInfo info() {
        ez::profiler::VkTrackInfo info;
        info.pDevice = &state();
        info.timestampPeriod = 2.5f;
        info.timestampValidBits = state().validBits;
        return info;
    }
    static void* load(const char* apName) {
        const std::string name(apName);
        if (state().missing.find(name) != state().missing.end()) {
            return nullptr;
        }
        if (name == "vkCmdWriteTimestamp") {
            return reinterpret_cast<void*>(&m_writeTimestamp);
        }
        if (name == "vkCreateQueryPool") {
            return reinterpret_cast<void*>(&m_createQueryPool);
        }
        if (name == "vkDestroyQueryPool") {
            return reinterpret_cast<void*>(&m_destroyQueryPool);
        }
        if ((name == "vkGetCalibratedTimestampsKHR") || (name == "vkGetCalibratedTimestampsEXT")) {
            return reinterpret_cast<void*>(&m_getCalibratedTimestamps);
        }
        if (name == "vkGetQueryPoolResults") {
            return reinterpret_cast<void*>(&m_getQueryPoolResults);
        }
        if ((name == "vkResetQueryPool") || (name == "vkResetQueryPoolEXT")) {
            return reinterpret_cast<void*>(&m_resetQueryPool);
        }
        return nullptr;
    }
    // The two clocks go on together.
    static void advance(uint64_t aTicks) {
        state().ticks += aTicks;
        TestClock::advance((aTicks * 5U) / 2U);
    }
    // The commands take that long each, up to the next timestamp.
    static void submit(CommandBuffer& aoCommandBuffer, uint64_t aTicks) {
        for (const auto query : aoCommandBuffer.queries) {
            advance(aTicks);
            state().queries[query].ticks = m_read();
            state().queries[query].available = true;
        }
        aoCommandBuffer.queries.clear();
    }

private:
    struct PoolInfo {
        int32_t sType;
        const void* pNext;
        uint32_t flags;
        int32_t queryType;
        uint32_t queryCount;
        uint32_t pipelineStatistics;
    };

private:
    static uint64_t m_read() {
        return (state().validBits < 64U) ? (state().ticks & ((1ULL << state().validBits) - 1U)) : state().ticks;
    }
    static void EZ_PROFILER_VK_CALL m_writeTimestamp(void* apCommandBuffer, uint32_t, uint64_t, uint32_t aQuery) {
        auto& query = state().queries[aQuery];
        state().misuseCount += query.cleared ? 0U : 1U;
        query.cleared = false;
        static_cast<CommandBuffer*>(apCommandBuffer)->queries.push_back(aQuery);
    }
    static int32_t EZ_PROFILER_VK_CALL m_createQueryPool(void*, const void* apInfo, const void*, uint64_t* apoPool) {
        const auto& info = *static_cast<const PoolInfo*>(apInfo);
        if (state().poolRefused) {
            return -2;
        }
        state().misuseCount += ((info.sType == 11) && (info.queryType == 2)) ? 0U : 1U;
        state().queries.assign(info.queryCount, Query());
        ++state().poolCount;
        *apoPool = 1U;
        return 0;
    }
    static void EZ_PROFILER_VK_CALL m_destroyQueryPool(void*, uint64_t, const void*) {
        --state().poolCount;
    }
    static int32_t EZ_PROFILER_VK_CALL m_getCalibratedTimestamps(void*, uint32_t, const void*, uint64_t* apoTicks, uint64_t* apoDeviation) {
        *apoTicks = m_read();
        *apoDeviation = 0U;
        return 0;
    }
    static int32_t EZ_PROFILER_VK_CALL m_getQueryPoolResults(
        void*, uint64_t, uint32_t aQuery, uint32_t, size_t, void* apoValues, uint64_t, uint32_t) {
        const auto& query = state().queries[aQuery];
        if (!query.available) {
            return 1;  // VK_NOT_READY
        }
        static_cast<uint64_t*>(apoValues)[0] = query.ticks;
        static_cast<uint64_t*>(apoValues)[1] = 1U;
        return 0;
    }
    static void EZ_PROFILER_VK_CALL m_resetQueryPool(void*, uint64_t, uint32_t aFirst, uint32_t aCount) {
        for (uint32_t idx = aFirst; idx < (aFirst + aCount); ++idx) {
            state().queries[idx].available = false;
            state().queries[idx].cleared = true;
        }
    }
};
