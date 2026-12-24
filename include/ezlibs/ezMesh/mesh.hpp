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

// ezMesh is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// A mesh as the meshers of nabla give it and draw it : triangles without
// indices, three vertices each, 9 floats a vertex (its position, its normal,
// its color, rgb from 0 to 1). What the readers share : the triangles collected
// corner by corner, a normal or a color absent from the file, the error that
// says where reading stopped, the numbers read whatever the locale.

#include "normals.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ez {
namespace mesh {

struct Mesh {
    std::vector<float> vertices;  // kFloatsPerVertex a vertex, three vertices a triangle
    bool normalsMade{false};      // the file gave no normal for some vertex : all of them made
    size_t getVertexCount() const {
        return vertices.size() / kFloatsPerVertex;
    }
    size_t getTriangleCount() const {
        return getVertexCount() / 3U;
    }
};

// what was wrong : a message, the line of a text (from 1), the byte of a binary ; 0 when it does not apply
struct Error {
    std::string message;
    size_t line{};
    size_t offset{};
};

// a corner of a triangle as a file gives it : what it has not stays absent
struct Corner {
    float position[3]{};
    float normal[3]{};
    float color[3]{};
    bool hasNormal{false};
    bool hasColor{false};
};

// the numbers of a text read with a dot, whatever the locale of the app : a sign, digits, a fraction, an exponent ;
// false for what is no number, the cursor left on it
class Numbers {
public:
    static bool readDouble(const char*& aoCursor, const char* aEnd, double& aoValue) {
        const char* cursor = aoCursor;
        bool negative = false;
        if ((cursor < aEnd) && ((*cursor == '-') || (*cursor == '+'))) {
            negative = (*cursor == '-');
            ++cursor;
        }
        uint64_t mantissa = 0U;
        int32_t exponent = 0;
        size_t digits = 0U;
        while ((cursor < aEnd) && isDigit(*cursor)) {
            addDigit(*cursor, mantissa, exponent, false);
            ++digits;
            ++cursor;
        }
        if ((cursor < aEnd) && (*cursor == '.')) {
            ++cursor;
            while ((cursor < aEnd) && isDigit(*cursor)) {
                addDigit(*cursor, mantissa, exponent, true);
                ++digits;
                ++cursor;
            }
        }
        if (digits == 0U) {
            return readNamed(aoCursor, aEnd, aoValue);
        }
        if ((cursor < aEnd) && ((*cursor == 'e') || (*cursor == 'E'))) {
            const char* exponentStart = cursor;
            ++cursor;
            bool exponentNegative = false;
            if ((cursor < aEnd) && ((*cursor == '-') || (*cursor == '+'))) {
                exponentNegative = (*cursor == '-');
                ++cursor;
            }
            if ((cursor >= aEnd) || !isDigit(*cursor)) {
                cursor = exponentStart;  // an e that starts no exponent ends the number
            } else {
                int32_t written = 0;
                while ((cursor < aEnd) && isDigit(*cursor)) {
                    if (written < 100000) {
                        written = (written * 10) + (*cursor - '0');
                    }
                    ++cursor;
                }
                exponent += exponentNegative ? -written : written;
            }
        }
        double value = static_cast<double>(mantissa);
        if (exponent != 0) {
            value *= std::pow(10.0, static_cast<double>(exponent));
        }
        aoValue = negative ? -value : value;
        aoCursor = cursor;
        return true;
    }
    static bool readFloat(const char*& aoCursor, const char* aEnd, float& aoValue) {
        double value = 0.0;
        if (!readDouble(aoCursor, aEnd, value)) {
            return false;
        }
        aoValue = static_cast<float>(value);
        return true;
    }
    // a whole number, its sign said or not
    static bool readInteger(const char*& aoCursor, const char* aEnd, int64_t& aoValue) {
        const char* cursor = aoCursor;
        bool negative = false;
        if ((cursor < aEnd) && ((*cursor == '-') || (*cursor == '+'))) {
            negative = (*cursor == '-');
            ++cursor;
        }
        if ((cursor >= aEnd) || !isDigit(*cursor)) {
            return false;
        }
        int64_t value = 0;
        while ((cursor < aEnd) && isDigit(*cursor)) {
            if (value < (INT64_MAX / 10)) {
                value = (value * 10) + (*cursor - '0');
            }
            ++cursor;
        }
        aoValue = negative ? -value : value;
        aoCursor = cursor;
        return true;
    }
    static bool isDigit(char aChr) {
        return (aChr >= '0') && (aChr <= '9');
    }

private:
    // a digit added to the mantissa while it holds 18 of them, the others only move the point
    static void addDigit(char aChr, uint64_t& aoMantissa, int32_t& aoExponent, bool aFraction) {
        if (aoMantissa < 100000000000000000ULL) {
            aoMantissa = (aoMantissa * 10U) + static_cast<uint64_t>(aChr - '0');
            if (aFraction) {
                --aoExponent;
            }
        } else if (!aFraction) {
            ++aoExponent;
        }
    }
    // nan and inf, as some writers give them
    static bool readNamed(const char*& aoCursor, const char* aEnd, double& aoValue) {
        const char* cursor = aoCursor;
        bool negative = false;
        if ((cursor < aEnd) && ((*cursor == '-') || (*cursor == '+'))) {
            negative = (*cursor == '-');
            ++cursor;
        }
        const size_t left = static_cast<size_t>(aEnd - cursor);
        if ((left >= 3U) && ((cursor[0] | 0x20) == 'n') && ((cursor[1] | 0x20) == 'a') && ((cursor[2] | 0x20) == 'n')) {
            aoValue = std::nan("");
            aoCursor = cursor + 3;
            return true;
        }
        if ((left >= 3U) && ((cursor[0] | 0x20) == 'i') && ((cursor[1] | 0x20) == 'n') && ((cursor[2] | 0x20) == 'f')) {
            aoValue = negative ? -HUGE_VAL : HUGE_VAL;
            aoCursor = cursor + 3;
            return true;
        }
        return false;
    }
};

// the triangles of a mesh collected corner by corner ; a normal absent from some corner : all of them made by
// Normals at the end, a color absent : black
class Builder {
public:
    void addTriangle(const Corner& aA, const Corner& aB, const Corner& aC) {
        addCorner(aA);
        addCorner(aB);
        addCorner(aC);
    }
    // the triangles of a polygon, as a fan from its first corner
    void addPolygon(const std::vector<Corner>& aCorners) {
        for (size_t cornerIdx = 2U; cornerIdx < aCorners.size(); ++cornerIdx) {
            addTriangle(aCorners[0], aCorners[cornerIdx - 1U], aCorners[cornerIdx]);
        }
    }
    size_t getVertexCount() const {
        return m_vertices.size() / kFloatsPerVertex;
    }
    // the mesh made, the builder emptied : its normals made smooth (Normals::Settings by default) when some corner
    // had none
    void finish(Mesh& aoMesh) {
        aoMesh.vertices.swap(m_vertices);
        aoMesh.normalsMade = m_missingNormal;
        if (m_missingNormal) {
            Normals::make(aoMesh.vertices, Normals::Settings());
        }
        m_vertices.clear();
        m_missingNormal = false;
    }

private:
    void addCorner(const Corner& aCorner) {
        for (size_t idx = 0U; idx < 3U; ++idx) {
            m_vertices.push_back(aCorner.position[idx]);
        }
        for (size_t idx = 0U; idx < 3U; ++idx) {
            m_vertices.push_back(aCorner.hasNormal ? aCorner.normal[idx] : 0.0f);
        }
        for (size_t idx = 0U; idx < 3U; ++idx) {
            m_vertices.push_back(aCorner.hasColor ? aCorner.color[idx] : 0.0f);
        }
        m_missingNormal = m_missingNormal || !aCorner.hasNormal;
    }

    std::vector<float> m_vertices;
    bool m_missingNormal{false};
};

// the extension of a path, lowered, without its dot ; empty when it has none
inline std::string extensionOf(const std::string& aPath) {
    const auto dot = aPath.find_last_of('.');
    const auto slash = aPath.find_last_of("/\\");
    if ((dot == std::string::npos) || ((slash != std::string::npos) && (dot < slash))) {
        return std::string();
    }
    std::string res = aPath.substr(dot + 1U);
    for (auto& chr : res) {
        if ((chr >= 'A') && (chr <= 'Z')) {
            chr = static_cast<char>(chr - 'A' + 'a');
        }
    }
    return res;
}

}  // namespace mesh
}  // namespace ez
