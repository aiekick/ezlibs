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

// The Wavefront obj reader : v (its color when the line gives one : v x y z r g
// b), vn, f (a polygon as a fan from its first corner ; v, v/vt, v//vn,
// v/vt/vn ; negative indices count from the last one read). The rest (vt, o, g,
// s, usemtl, mtllib, l, p...) is read past. An index out of the file, a number
// that is none, a face of less than three corners : an error that says its line.

#include "mesh.hpp"

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace ez {
namespace mesh {

class Obj {
public:
    static bool read(const std::string& aText, Mesh& aoMesh, Error& aoError) {
        std::vector<float> positions;
        std::vector<float> colors;
        std::vector<bool> hasColor;
        std::vector<float> normals;
        std::vector<Corner> corners;
        Builder builder;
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
            if (keyword == "v") {
                float values[7]{};
                size_t count = 0U;
                skipSpaces(cursor, lineEnd);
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
                positions.insert(positions.end(), values, values + 3);
                const bool colored = (count >= 6U);
                colors.insert(colors.end(), values + 3, values + 6);
                hasColor.push_back(colored);
            } else if (keyword == "vn") {
                float values[3]{};
                for (size_t axis = 0U; axis < 3U; ++axis) {
                    skipSpaces(cursor, lineEnd);
                    if (!Numbers::readFloat(cursor, lineEnd, values[axis])) {
                        return fail(aoError, "a normal has less than three numbers", line);
                    }
                }
                normals.insert(normals.end(), values, values + 3);
            } else if (keyword == "f") {
                corners.clear();
                skipSpaces(cursor, lineEnd);
                while ((cursor < lineEnd) && (*cursor != '#')) {
                    Corner corner;
                    if (!readCorner(cursor, lineEnd, positions, colors, hasColor, normals, corner, aoError, line)) {
                        return false;
                    }
                    corners.push_back(corner);
                    skipSpaces(cursor, lineEnd);
                }
                if (corners.size() < 3U) {
                    return fail(aoError, "a face has less than three corners", line);
                }
                builder.addPolygon(corners);
            }
            cursor = next;
        }
        builder.finish(aoMesh);
        return true;
    }

    static bool readFile(const std::string& aFilePath, Mesh& aoMesh, Error& aoError) {
        std::ifstream file(aFilePath, std::ios::in | std::ios::binary);
        if (!file.is_open()) {
            aoError = Error();
            aoError.message = "the file cannot be read : " + aFilePath;
            return false;
        }
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        return read(text, aoMesh, aoError);
    }

private:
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
    // a corner of a face : v, v/vt, v//vn or v/vt/vn
    static bool readCorner(const char*& aoCursor, const char* aEnd, const std::vector<float>& aPositions, const std::vector<float>& aColors,
        const std::vector<bool>& aHasColor, const std::vector<float>& aNormals, Corner& aoCorner, Error& aoError, size_t aLine) {
        int64_t index = 0;
        if (!Numbers::readInteger(aoCursor, aEnd, index)) {
            return fail(aoError, "a face has a corner that is no index", aLine);
        }
        size_t rank = 0U;
        if (!rankOf(index, aPositions.size() / 3U, rank)) {
            return fail(aoError, "a face names the vertex " + std::to_string(index) + ", the file has " + std::to_string(aPositions.size() / 3U) + " before it",
                aLine);
        }
        for (size_t axis = 0U; axis < 3U; ++axis) {
            aoCorner.position[axis] = aPositions[(rank * 3U) + axis];
            aoCorner.color[axis] = aColors[(rank * 3U) + axis];
        }
        aoCorner.hasColor = aHasColor[rank];
        if ((aoCursor < aEnd) && (*aoCursor == '/')) {
            ++aoCursor;
            int64_t unused = 0;
            Numbers::readInteger(aoCursor, aEnd, unused);  // the texture coordinate, not kept
            if ((aoCursor < aEnd) && (*aoCursor == '/')) {
                ++aoCursor;
                int64_t normalIndex = 0;
                if (!Numbers::readInteger(aoCursor, aEnd, normalIndex)) {
                    return fail(aoError, "a face has a normal that is no index", aLine);
                }
                size_t normalRank = 0U;
                if (!rankOf(normalIndex, aNormals.size() / 3U, normalRank)) {
                    return fail(aoError,
                        "a face names the normal " + std::to_string(normalIndex) + ", the file has " + std::to_string(aNormals.size() / 3U) + " before it",
                        aLine);
                }
                for (size_t axis = 0U; axis < 3U; ++axis) {
                    aoCorner.normal[axis] = aNormals[(normalRank * 3U) + axis];
                }
                aoCorner.hasNormal = true;
            }
        }
        if ((aoCursor < aEnd) && !isSpace(*aoCursor) && (*aoCursor != '#')) {
            return fail(aoError, "a face has a corner that is no index", aLine);
        }
        return true;
    }
};

}  // namespace mesh
}  // namespace ez
