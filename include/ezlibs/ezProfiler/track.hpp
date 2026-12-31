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

// What the profiler gives to read : plain data, that says nothing of who measured
// it nor of who draws it.
//
//   Track : one line of time (a thread, a context of the gpu), its past in trees
//   Tree  : a zone opened with none around it, and all that ran inside
//   Zone  : one call, from its begin to its end
//   Frame : one turn of the main loop, its number is written on the trees
//
// Every time is in nanoseconds, on one clock for all the tracks.

// Raised when what is given here, or how it is measured, changes in a way its readers
// must follow : they say the one they were written for.
#ifdef EZ_PROFILER_VERSION
#error "ezProfiler comes twice in this file, from two places : keep one of them (ezlibs, or the copy a library carries)"
#endif
#define EZ_PROFILER_VERSION 1

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace ez {
namespace profiler {

class Hash {
public:
    static uint64_t text(uint64_t aSeed, const char* apText) {
        uint64_t hash = aSeed;
        for (const char* pChar = apText; *pChar != '\0'; ++pChar) {
            hash = (hash ^ static_cast<uint8_t>(*pChar)) * 1099511628211ULL;
        }
        return (hash ^ 0xFFU) * 1099511628211ULL;  // the end of the text counts : "ab","c" is not "a","bc"
    }
    static uint64_t combine(uint64_t aFirst, uint64_t aSecond) {
        uint64_t hash = aFirst ^ (aSecond + 0x9E3779B97F4A7C15ULL + (aFirst << 6U) + (aFirst >> 2U));
        hash = (hash ^ (hash >> 30U)) * 0xBF58476D1CE4E5B9ULL;
        hash = (hash ^ (hash >> 27U)) * 0x94D049BB133111EBULL;
        return hash ^ (hash >> 31U);
    }
};

// The two texts of a zone, kept once however many times it runs.
struct Label {
    std::string section;
    std::string name;
    uint64_t hash{};
};

struct Zone {
    uint64_t begin{};
    uint64_t end{};
    // the same zone keeps its id from one frame to the next : its label, its key, its
    // parents, and its rank when a parent calls it several times
    uint64_t id{};
    const Label* pLabel{nullptr};  // alive as long as a copy of its track
    uint32_t depth{};
    uint32_t parent{};  // its index in the tree, the root is its own parent
    uint32_t next{};    // the index after its last descendant, 0 while it runs

    bool isRunning() const {
        return next == 0U;
    }
    uint64_t getDuration() const {
        return isRunning() ? 0U : (end - begin);
    }
};

struct Tree {
    std::vector<Zone> zones;  // a parent before its children, in the order of the calls : [0] is the root
    uint64_t frame{};         // the frame it began in, 0 = none
};

struct Frame {
    uint64_t begin{};
    uint64_t end{};
    uint64_t number{};   // from 1
    uint64_t trackId{};  // the thread that runs the frames
};

// A zone over its last frames.
struct Average {
    uint64_t offset{};  // from the begin of its root
    uint64_t duration{};
    uint64_t minDuration{};
    uint64_t maxDuration{};
    uint32_t count{};  // how many calls it is made of
};

// The last calls of one zone.
class AverageWindow {
private:
    struct Sample {
        uint64_t offset;
        uint64_t duration;
    };
    std::vector<Sample> m_samples;
    size_t m_next{};
    uint64_t m_offsetSum{};
    uint64_t m_durationSum{};
    uint64_t m_lastTree{};

public:
    void add(uint64_t aOffset, uint64_t aDuration, size_t aMaxCount, uint64_t aTree) {
        const Sample sample = {aOffset, aDuration};
        if (m_samples.size() < aMaxCount) {
            m_samples.push_back(sample);
        } else {
            m_offsetSum -= m_samples[m_next].offset;
            m_durationSum -= m_samples[m_next].duration;
            m_samples[m_next] = sample;
            m_next = (m_next + 1U) % m_samples.size();
        }
        m_offsetSum += aOffset;
        m_durationSum += aDuration;
        m_lastTree = aTree;
    }
    uint64_t getLastTree() const {
        return m_lastTree;
    }
    Average get() const {
        Average average;
        if (m_samples.empty()) {
            return average;
        }
        average.count = static_cast<uint32_t>(m_samples.size());
        average.offset = m_offsetSum / m_samples.size();
        average.duration = m_durationSum / m_samples.size();
        average.minDuration = m_samples[0].duration;
        for (const auto& sample : m_samples) {
            average.minDuration = (sample.duration < average.minDuration) ? sample.duration : average.minDuration;
            average.maxDuration = (sample.duration > average.maxDuration) ? sample.duration : average.maxDuration;
        }
        return average;
    }
};

enum TrackKind {
    TrackKind_Thread = 0,
    TrackKind_Gpu  // a context or a queue : its times come a few frames after the zones
};

struct Track {
    uint64_t id{};
    TrackKind kind{TrackKind_Thread};
    std::string name;
    bool alive{true};         // its thread still runs, its context still lives
    uint64_t waitingFrame{};  // the oldest frame whose times did not all come yet, 0 = none
    uint64_t droppedZones{};  // the zones there was no room for
    size_t zoneCount{};       // in the trees below
    std::deque<Tree> trees;   // the oldest first
    Tree running;             // what is open now, without a zone when nothing is
    std::unordered_map<uint64_t, AverageWindow> averages;  // by the id of the zone
    std::shared_ptr<const void> pLabels;                   // who owns the labels

    // False : this zone never came to its end.
    bool getAverage(uint64_t aZoneId, Average& aoAverage) const {
        const auto found = averages.find(aZoneId);
        if (found == averages.end()) {
            return false;
        }
        aoAverage = found->second.get();
        return true;
    }
    // What this track ran for a frame. The pointers hold until the next collect.
    std::vector<const Tree*> getTreesOfFrame(uint64_t aNumber) const {
        std::vector<const Tree*> found;
        for (const auto& tree : trees) {
            if (tree.frame == aNumber) {
                found.push_back(&tree);
            }
        }
        return found;
    }
};

}  // namespace profiler
}  // namespace ez
