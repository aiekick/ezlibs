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

// The Wavefront obj reader, as a model : a mesh of each object (o) for each way
// it draws (its faces, its lines, its points), each with an instance of no
// move (an obj places nothing). v (its color when the line gives one : v x y z r
// g b), vt (u v, as the file gives them), vn ; f a polygon made triangles from
// its first corner (the one change it needs) ; l a line of segments ; p points.
// A vertex is a position with its texture coordinate and its normal (v, v/vt,
// v//vn, v/vt/vn), shared by the corners that name the same ; negative indices
// count from the last one read ; a mesh none of whose corners names a vt has
// no uvs, the others 0 0 where a corner names none. The rest (g, s, usemtl,
// mtllib...) is read past. An index out of the file, a number that is none, a
// face of less than three corners : an error that says its line.

#include "model.hpp"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace ez {
namespace mesh {

class Obj {
public:
    static bool readModel(const std::string& aText, Model& aoModel, Error& aoError) {
        Reading reading;
        aoModel = Model();
        const char* cursor = aText.data();
        const char* const end = cursor + aText.size();
        size_t line = 0U;
        while (cursor < end) {
            ++line;
            const char* lineEnd = cursor;
            while ((lineEnd < end) && (*lineEnd != '\n') && (*lineEnd != '\r')) {
                ++lineEnd;
            }
            const char* next = lineEnd;
            if ((next < end) && (*next == '\r')) {
                ++next;
            }
            if ((next < end) && (*next == '\n')) {
                ++next;
            }
            skipSpaces(cursor, lineEnd);
            const char* word = cursor;
            while ((cursor < lineEnd) && !isSpace(*cursor)) {
                ++cursor;
            }
            const std::string keyword(word, cursor);
            skipSpaces(cursor, lineEnd);
            if (keyword == "v") {
                float values[7]{};
                size_t count = 0U;
                while ((cursor < lineEnd) && (*cursor != '#') && (count < 7U)) {
                    if (!Numbers::readFloat(cursor, lineEnd, values[count])) {
                        return fail(aoError, "a vertex has a value that is no number", line);
                    }
                    ++count;
                    skipSpaces(cursor, lineEnd);
                }
                if (count < 3U) {
                    return fail(aoError, "a vertex has less than three coordinates", line);
                }
                reading.positions.insert(reading.positions.end(), values, values + 3);
                reading.colors.insert(reading.colors.end(), values + 3, values + 6);
                reading.hasColor.push_back(count >= 6U);
            } else if (keyword == "vt") {
                float values[2]{};
                for (size_t axis = 0U; axis < 2U; ++axis) {
                    skipSpaces(cursor, lineEnd);
                    if (!Numbers::readFloat(cursor, lineEnd, values[axis])) {
                        return fail(aoError, "a texture coordinate has less than two numbers", line);
                    }
                }
                reading.uvs.insert(reading.uvs.end(), values, values + 2);
            } else if (keyword == "vn") {
                float values[3]{};
                for (size_t axis = 0U; axis < 3U; ++axis) {
                    skipSpaces(cursor, lineEnd);
                    if (!Numbers::readFloat(cursor, lineEnd, values[axis])) {
                        return fail(aoError, "a normal has less than three numbers", line);
                    }
                }
                reading.normals.insert(reading.normals.end(), values, values + 3);
            } else if (keyword == "o") {
                reading.flush(aoModel);
                reading.object = std::string(cursor, lineEnd);
                while ((!reading.object.empty()) && isSpace(reading.object.back())) {
                    reading.object.pop_back();
                }
            } else if ((keyword == "f") || (keyword == "l") || (keyword == "p")) {
                const auto partIdx = (keyword == "f") ? 0U : ((keyword == "l") ? 1U : 2U);
                std::vector<uint32_t> corners;
                while ((cursor < lineEnd) && (*cursor != '#')) {
                    uint32_t vertex = 0U;
                    if (!readCorner(cursor, lineEnd, reading, reading.parts[partIdx], vertex, aoError, line)) {
                        return false;
                    }
                    corners.push_back(vertex);
                    skipSpaces(cursor, lineEnd);
                }
                auto& indices = reading.parts[partIdx].mesh.indices;
                if (partIdx == 0U) {
                    if (corners.size() < 3U) {
                        return fail(aoError, "a face has less than three corners", line);
                    }
                    for (size_t cornerIdx = 2U; cornerIdx < corners.size(); ++cornerIdx) {
                        indices.push_back(corners[0]);
                        indices.push_back(corners[cornerIdx - 1U]);
                        indices.push_back(corners[cornerIdx]);
                    }
                } else if (partIdx == 1U) {
                    if (corners.size() < 2U) {
                        return fail(aoError, "a line has less than two vertices", line);
                    }
                    for (size_t cornerIdx = 1U; cornerIdx < corners.size(); ++cornerIdx) {
                        indices.push_back(corners[cornerIdx - 1U]);
                        indices.push_back(corners[cornerIdx]);
                    }
                } else {
                    indices.insert(indices.end(), corners.begin(), corners.end());
                }
            }
            cursor = next;
        }
        reading.flush(aoModel);
        return true;
    }

    static bool readModelFile(const std::string& aFilePath, Model& aoModel, Error& aoError) {
        std::string text;
        if (!readText(aFilePath, text, aoError)) {
            return false;
        }
        return readModel(text, aoModel, aoError);
    }

    // the triangles of the model in one mesh (Models::unfold)
    static bool read(const std::string& aText, Mesh& aoMesh, Error& aoError) {
        Model model;
        if (!readModel(aText, model, aoError)) {
            return false;
        }
        Models::unfold(model, aoMesh);
        return true;
    }

    static bool readFile(const std::string& aFilePath, Mesh& aoMesh, Error& aoError) {
        std::string text;
        if (!readText(aFilePath, text, aoError)) {
            return false;
        }
        return read(text, aoMesh, aoError);
    }

private:
    // a vertex of a mesh being read : the ranks of its position, its texture coordinate and its normal (+1, 0 for none)
    struct Corner {
        size_t position{0U};
        size_t uv{0U};
        size_t normal{0U};
        bool operator<(const Corner& aOther) const {
            if (position != aOther.position) {
                return position < aOther.position;
            }
            if (uv != aOther.uv) {
                return uv < aOther.uv;
            }
            return normal < aOther.normal;
        }
    };
    // a mesh being read : its vertices, by what they are made of ; its uvs, 0 0 where a corner names none
    struct Part {
        ModelMesh mesh;
        std::map<Corner, uint32_t> vertexOf;
        bool missingNormal{false};
        bool hasUv{false};
    };
    // what is read so far : the vertices, the normals ; the meshes of the object being read, its faces, its lines,
    // its points
    struct Reading {
        std::vector<float> positions;
        std::vector<float> colors;
        std::vector<bool> hasColor;
        std::vector<float> normals;
        std::vector<float> uvs;
        std::string object;
        Part parts[3];
        Reading() {
            parts[0].mesh.primitive = Primitive::Triangles;
            parts[1].mesh.primitive = Primitive::Lines;
            parts[2].mesh.primitive = Primitive::Points;
        }
        // the meshes of the object read go to the model, each with its instance ; the next object starts empty
        void flush(Model& aoModel) {
            for (auto& part : parts) {
                if (part.mesh.indices.empty()) {
                    continue;
                }
                part.mesh.name = object;
                if (!part.hasUv) {
                    part.mesh.uvs.clear();
                }
                Models::finish(part.mesh, part.missingNormal);
                Instance instance;
                instance.mesh = aoModel.meshes.size();
                instance.name = object;
                aoModel.meshes.push_back(part.mesh);
                aoModel.instances.push_back(instance);
                const auto primitive = part.mesh.primitive;
                part = Part();
                part.mesh.primitive = primitive;
            }
        }
    };

    static bool readText(const std::string& aFilePath, std::string& aoText, Error& aoError) {
        std::ifstream file(aFilePath, std::ios::in | std::ios::binary);
        if (!file.is_open()) {
            aoError = Error();
            aoError.message = "the file cannot be read : " + aFilePath;
            return false;
        }
        aoText.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        return true;
    }
    static bool isSpace(char aChr) {
        return (aChr == ' ') || (aChr == '\t');
    }
    static void skipSpaces(const char*& aoCursor, const char* aEnd) {
        while ((aoCursor < aEnd) && isSpace(*aoCursor)) {
            ++aoCursor;
        }
    }
    static bool fail(Error& aoError, const std::string& aMessage, size_t aLine) {
        aoError = Error();
        aoError.message = aMessage;
        aoError.line = aLine;
        return false;
    }
    // an index of the file made a rank : from 1, or negative from the last one read ; false out of what was read
    static bool rankOf(int64_t aIndex, size_t aCount, size_t& aoRank) {
        const int64_t rank = (aIndex > 0) ? (aIndex - 1) : (static_cast<int64_t>(aCount) + aIndex);
        if ((aIndex == 0) || (rank < 0) || (rank >= static_cast<int64_t>(aCount))) {
            return false;
        }
        aoRank = static_cast<size_t>(rank);
        return true;
    }
    // a corner : v, v/vt, v//vn or v/vt/vn ; the vertex of its position, its texture coordinate and its normal, made at
    // its first corner
    static bool readCorner(const char*& aoCursor, const char* aEnd, const Reading& aReading, Part& aoPart, uint32_t& aoVertex, Error& aoError, size_t aLine) {
        int64_t index = 0;
        if (!Numbers::readInteger(aoCursor, aEnd, index)) {
            return fail(aoError, "a corner is no index", aLine);
        }
        size_t rank = 0U;
        const size_t positionCount = aReading.positions.size() / 3U;
        if (!rankOf(index, positionCount, rank)) {
            return fail(aoError, "a corner names the vertex " + std::to_string(index) + ", the file has " + std::to_string(positionCount) + " before it",
                aLine);
        }
        bool hasNormal = false;
        size_t normalRank = 0U;
        bool hasUv = false;
        size_t uvRank = 0U;
        if ((aoCursor < aEnd) && (*aoCursor == '/')) {
            ++aoCursor;
            if ((aoCursor < aEnd) && (*aoCursor != '/')) {
                int64_t uvIndex = 0;
                if (!Numbers::readInteger(aoCursor, aEnd, uvIndex)) {
                    return fail(aoError, "a corner has a texture coordinate that is no index", aLine);
                }
                const size_t uvCount = aReading.uvs.size() / kFloatsPerUv;
                if (!rankOf(uvIndex, uvCount, uvRank)) {
                    return fail(aoError,
                        "a corner names the texture coordinate " + std::to_string(uvIndex) + ", the file has " + std::to_string(uvCount) + " before it",
                        aLine);
                }
                hasUv = true;
            }
            if ((aoCursor < aEnd) && (*aoCursor == '/')) {
                ++aoCursor;
                int64_t normalIndex = 0;
                if (!Numbers::readInteger(aoCursor, aEnd, normalIndex)) {
                    return fail(aoError, "a corner has a normal that is no index", aLine);
                }
                const size_t normalCount = aReading.normals.size() / 3U;
                if (!rankOf(normalIndex, normalCount, normalRank)) {
                    return fail(aoError,
                        "a corner names the normal " + std::to_string(normalIndex) + ", the file has " + std::to_string(normalCount) + " before it",
                        aLine);
                }
                hasNormal = true;
            }
        }
        if ((aoCursor < aEnd) && !isSpace(*aoCursor) && (*aoCursor != '#')) {
            return fail(aoError, "a corner is no index", aLine);
        }
        Corner key;
        key.position = rank;
        key.uv = hasUv ? (uvRank + 1U) : 0U;
        key.normal = hasNormal ? (normalRank + 1U) : 0U;
        const auto found = aoPart.vertexOf.find(key);
        if (found != aoPart.vertexOf.end()) {
            aoVertex = found->second;
            return true;
        }
        auto& vertices = aoPart.mesh.vertices;
        aoVertex = static_cast<uint32_t>(vertices.size() / kFloatsPerVertex);
        vertices.insert(vertices.end(), &aReading.positions[rank * 3U], &aReading.positions[rank * 3U] + 3);
        for (size_t axis = 0U; axis < 3U; ++axis) {
            vertices.push_back(hasNormal ? aReading.normals[(normalRank * 3U) + axis] : 0.0f);
        }
        for (size_t channel = 0U; channel < 3U; ++channel) {
            vertices.push_back(aReading.hasColor[rank] ? aReading.colors[(rank * 3U) + channel] : 0.0f);
        }
        for (size_t axis = 0U; axis < kFloatsPerUv; ++axis) {
            aoPart.mesh.uvs.push_back(hasUv ? aReading.uvs[(uvRank * kFloatsPerUv) + axis] : 0.0f);
        }
        aoPart.hasUv = aoPart.hasUv || hasUv;
        aoPart.missingNormal = aoPart.missingNormal || !hasNormal;
        aoPart.vertexOf[key] = aoVertex;
        return true;
    }
};

}  // namespace mesh
}  // namespace ez
