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

// The normals of a mesh made again from its triangles (9 floats a vertex :
// position, normal, color ; three vertices a triangle, no indices), in place :
// - flat : each vertex takes the normal of its triangle ;
// - smooth : the vertices at the same place (within weld, a part of the
//   diagonal of the box of the mesh) are one, each takes the normals of the
//   triangles around it, weighed by their areas ; a triangle turned more than
//   angle degrees from its own is left out (its edge stays sharp ; 180 : none).
// A triangle is turned to the side its vertices' normals were : the order of
// its vertices matters only where they had none. A triangle of no area keeps
// the normals it had.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ez {
namespace mesh {

// the floats of a vertex : position xyz, normal xyz, color rgb
const size_t kFloatsPerVertex = 9U;
// a texture coordinate of a vertex : u, v
const size_t kFloatsPerUv = 2U;

class Normals {
public:
    struct Settings {
        double angle{180.0};    // smooth : the angle, in degrees, beyond which a triangle around a place is left out
        bool smooth{true};      // smooth, else flat
        double weld{0.00001};   // smooth : how close two vertices are to be one place, a part of the diagonal
    };

    static void make(std::vector<float>& aoVertices, const Settings& aSettings) {
        const size_t vertexCount = (aoVertices.size() / kFloatsPerVertex / 3U) * 3U;
        const size_t triangleCount = vertexCount / 3U;
        std::vector<double> faces(triangleCount * 3U);
        for (size_t triIdx = 0U; triIdx < triangleCount; ++triIdx) {
            faceNormal(aoVertices, triIdx, &faces[triIdx * 3U]);
        }
        if (!aSettings.smooth) {
            for (size_t vertexIdx = 0U; vertexIdx < vertexCount; ++vertexIdx) {
                put(aoVertices, vertexIdx, &faces[(vertexIdx / 3U) * 3U]);
            }
            return;
        }
        const double tolerance = std::max(aSettings.weld * diagonalOf(aoVertices, vertexCount), 1e-12);
        std::vector<uint32_t> place;
        const size_t placeCount = weld(aoVertices, vertexCount, tolerance, place);
        // the triangles around each place : first[p] to first[p + 1] in around
        std::vector<uint32_t> first(placeCount + 1U, 0U);
        for (size_t vertexIdx = 0U; vertexIdx < vertexCount; ++vertexIdx) {
            ++first[place[vertexIdx] + 1U];
        }
        for (size_t placeIdx = 0U; placeIdx < placeCount; ++placeIdx) {
            first[placeIdx + 1U] += first[placeIdx];
        }
        std::vector<uint32_t> around(vertexCount);
        std::vector<uint32_t> filled(first.begin(), first.end() - 1);
        for (size_t vertexIdx = 0U; vertexIdx < vertexCount; ++vertexIdx) {
            around[filled[place[vertexIdx]]++] = static_cast<uint32_t>(vertexIdx / 3U);
        }
        std::vector<double> unit(triangleCount * 3U, 0.0);
        for (size_t triIdx = 0U; triIdx < triangleCount; ++triIdx) {
            const double* pFace = &faces[triIdx * 3U];
            const double length = std::sqrt((pFace[0] * pFace[0]) + (pFace[1] * pFace[1]) + (pFace[2] * pFace[2]));
            if (length > 0.0) {
                for (size_t axis = 0U; axis < 3U; ++axis) {
                    unit[(triIdx * 3U) + axis] = pFace[axis] / length;
                }
            }
        }
        const double clamped = std::min(180.0, std::max(0.0, aSettings.angle));
        const double limit = std::cos(clamped * 3.14159265358979323846 / 180.0);
        for (size_t vertexIdx = 0U; vertexIdx < vertexCount; ++vertexIdx) {
            const size_t own = vertexIdx / 3U;
            double sum[3] = {0.0, 0.0, 0.0};
            for (uint32_t aroundIdx = first[place[vertexIdx]]; aroundIdx < first[place[vertexIdx] + 1U]; ++aroundIdx) {
                const size_t other = around[aroundIdx];
                const double turn = (unit[own * 3U] * unit[other * 3U]) + (unit[(own * 3U) + 1U] * unit[(other * 3U) + 1U]) +
                    (unit[(own * 3U) + 2U] * unit[(other * 3U) + 2U]);
                if ((other == own) || (turn >= (limit - 1e-9))) {
                    for (size_t axis = 0U; axis < 3U; ++axis) {
                        sum[axis] += faces[(other * 3U) + axis];
                    }
                }
            }
            put(aoVertices, vertexIdx, sum);
        }
    }

    // the normals of a mesh of shared vertices, in place : each vertex takes the normals of the triangles around it
    // (aCorners, three vertices a triangle), weighed by their areas, the vertices at the same place (within weld) as
    // one ; a triangle turned to the side its vertices' normals were. the angle is not read : no vertex is split, the
    // vertices stay those of the file
    static void makeShared(std::vector<float>& aoVertices, const std::vector<uint32_t>& aCorners, const Settings& aSettings) {
        const size_t vertexCount = aoVertices.size() / kFloatsPerVertex;
        const size_t triangleCount = aCorners.size() / 3U;
        const double tolerance = std::max(aSettings.weld * diagonalOf(aoVertices, vertexCount), 1e-12);
        std::vector<uint32_t> place;
        const size_t placeCount = weld(aoVertices, vertexCount, tolerance, place);
        std::vector<double> sums(placeCount * 3U, 0.0);
        for (size_t triIdx = 0U; triIdx < triangleCount; ++triIdx) {
            const uint32_t* pCorner = &aCorners[triIdx * 3U];
            if ((pCorner[0] >= vertexCount) || (pCorner[1] >= vertexCount) || (pCorner[2] >= vertexCount)) {
                continue;
            }
            const float* pA = &aoVertices[pCorner[0] * kFloatsPerVertex];
            const float* pB = &aoVertices[pCorner[1] * kFloatsPerVertex];
            const float* pC = &aoVertices[pCorner[2] * kFloatsPerVertex];
            double face[3];
            normalOf(pA, pB, pC, face);
            for (size_t cornerIdx = 0U; cornerIdx < 3U; ++cornerIdx) {
                double* pSum = &sums[place[pCorner[cornerIdx]] * 3U];
                for (size_t axis = 0U; axis < 3U; ++axis) {
                    pSum[axis] += face[axis];
                }
            }
        }
        for (size_t vertexIdx = 0U; vertexIdx < vertexCount; ++vertexIdx) {
            put(aoVertices, vertexIdx, &sums[place[vertexIdx] * 3U]);
        }
    }

private:
    // the normal of three vertices, its length twice their area, turned to the side of their normals
    static void normalOf(const float* apA, const float* apB, const float* apC, double* apoNormal) {
        const double e1[3] = {static_cast<double>(apB[0]) - apA[0], static_cast<double>(apB[1]) - apA[1], static_cast<double>(apB[2]) - apA[2]};
        const double e2[3] = {static_cast<double>(apC[0]) - apA[0], static_cast<double>(apC[1]) - apA[1], static_cast<double>(apC[2]) - apA[2]};
        double normal[3] = {(e1[1] * e2[2]) - (e1[2] * e2[1]), (e1[2] * e2[0]) - (e1[0] * e2[2]), (e1[0] * e2[1]) - (e1[1] * e2[0])};
        const double given[3] = {static_cast<double>(apA[3]) + apB[3] + apC[3], static_cast<double>(apA[4]) + apB[4] + apC[4],
            static_cast<double>(apA[5]) + apB[5] + apC[5]};
        if (((normal[0] * given[0]) + (normal[1] * given[1]) + (normal[2] * given[2])) < 0.0) {
            for (size_t axis = 0U; axis < 3U; ++axis) {
                normal[axis] = -normal[axis];
            }
        }
        for (size_t axis = 0U; axis < 3U; ++axis) {
            apoNormal[axis] = normal[axis];
        }
    }

    // the normal of a triangle, its length twice its area, turned to the side of its vertices' normals
    static void faceNormal(const std::vector<float>& aVertices, size_t aTriangle, double* apoNormal) {
        const float* pA = &aVertices[(aTriangle * 3U) * kFloatsPerVertex];
        normalOf(pA, pA + kFloatsPerVertex, pA + (2U * kFloatsPerVertex), apoNormal);
    }

    // a normal written at a vertex, of length 1 ; one of no length leaves the vertex its own
    static void put(std::vector<float>& aoVertices, size_t aVertex, const double* apNormal) {
        const double length = std::sqrt((apNormal[0] * apNormal[0]) + (apNormal[1] * apNormal[1]) + (apNormal[2] * apNormal[2]));
        if (length > 0.0) {
            float* pNormal = &aoVertices[(aVertex * kFloatsPerVertex) + 3U];
            for (size_t axis = 0U; axis < 3U; ++axis) {
                pNormal[axis] = static_cast<float>(apNormal[axis] / length);
            }
        }
    }

    // the diagonal of the box around the vertices, 0 without any
    static double diagonalOf(const std::vector<float>& aVertices, size_t aVertexCount) {
        if (aVertexCount == 0U) {
            return 0.0;
        }
        double low[3] = {aVertices[0], aVertices[1], aVertices[2]};
        double high[3] = {aVertices[0], aVertices[1], aVertices[2]};
        for (size_t vertexIdx = 1U; vertexIdx < aVertexCount; ++vertexIdx) {
            for (size_t axis = 0U; axis < 3U; ++axis) {
                const double value = aVertices[(vertexIdx * kFloatsPerVertex) + axis];
                low[axis] = std::min(low[axis], value);
                high[axis] = std::max(high[axis], value);
            }
        }
        const double size[3] = {high[0] - low[0], high[1] - low[1], high[2] - low[2]};
        return std::sqrt((size[0] * size[0]) + (size[1] * size[1]) + (size[2] * size[2]));
    }

    // each vertex's place : the vertices within the tolerance of one another are one. a grid of that step in a table
    // of open addressing : a vertex takes the place of its cell, else the one of a neighbor cell within the
    // tolerance, else its own. the count of places
    static size_t weld(const std::vector<float>& aVertices, size_t aVertexCount, double aTolerance, std::vector<uint32_t>& aoPlace) {
        aoPlace.assign(aVertexCount, 0U);
        size_t size = 1U;
        while (size < (aVertexCount * 2U)) {
            size *= 2U;
        }
        const size_t mask = size - 1U;
        std::vector<int64_t> cells(size * 3U, 0);
        std::vector<int64_t> slots(size, -1);
        std::vector<double> where;
        where.reserve(aVertexCount * 3U);
        size_t placeCount = 0U;
        for (size_t vertexIdx = 0U; vertexIdx < aVertexCount; ++vertexIdx) {
            const float* pPos = &aVertices[vertexIdx * kFloatsPerVertex];
            const int64_t cell[3] = {static_cast<int64_t>(std::floor((pPos[0] / aTolerance) + 0.5)),
                static_cast<int64_t>(std::floor((pPos[1] / aTolerance) + 0.5)), static_cast<int64_t>(std::floor((pPos[2] / aTolerance) + 0.5))};
            size_t ownSlot = 0U;
            int64_t found = find(cells, slots, mask, cell[0], cell[1], cell[2], ownSlot);
            for (int32_t neighbor = 0; (found < 0) && (neighbor < 27); ++neighbor) {
                if (neighbor == 13) {
                    continue;
                }
                size_t unusedSlot = 0U;
                const int64_t other = find(cells, slots, mask, cell[0] + (neighbor % 3) - 1, cell[1] + ((neighbor / 3) % 3) - 1,
                    cell[2] + (neighbor / 9) - 1, unusedSlot);
                if (other >= 0) {
                    const double* pWhere = &where[static_cast<size_t>(other) * 3U];
                    const double gap[3] = {pPos[0] - pWhere[0], pPos[1] - pWhere[1], pPos[2] - pWhere[2]};
                    if (std::sqrt((gap[0] * gap[0]) + (gap[1] * gap[1]) + (gap[2] * gap[2])) <= aTolerance) {
                        found = other;
                    }
                }
            }
            if (found < 0) {
                found = static_cast<int64_t>(placeCount++);
                where.push_back(pPos[0]);
                where.push_back(pPos[1]);
                where.push_back(pPos[2]);
                cells[ownSlot * 3U] = cell[0];
                cells[(ownSlot * 3U) + 1U] = cell[1];
                cells[(ownSlot * 3U) + 2U] = cell[2];
                slots[ownSlot] = found;
            }
            aoPlace[vertexIdx] = static_cast<uint32_t>(found);
        }
        return placeCount;
    }

    // the place of a cell, -1 when it has none : aoSlot then the free slot where it would go
    static int64_t find(const std::vector<int64_t>& aCells, const std::vector<int64_t>& aSlots, size_t aMask, int64_t aX, int64_t aY, int64_t aZ,
        size_t& aoSlot) {
        const uint64_t mixed = (static_cast<uint64_t>(aX) * 73856093ULL) ^ (static_cast<uint64_t>(aY) * 19349663ULL) ^ (static_cast<uint64_t>(aZ) * 83492791ULL);
        for (size_t slot = static_cast<size_t>(mixed) & aMask;; slot = (slot + 1U) & aMask) {
            if (aSlots[slot] < 0) {
                aoSlot = slot;
                return -1;
            }
            if ((aCells[slot * 3U] == aX) && (aCells[(slot * 3U) + 1U] == aY) && (aCells[(slot * 3U) + 2U] == aZ)) {
                aoSlot = slot;
                return aSlots[slot];
            }
        }
    }
};

}  // namespace mesh
}  // namespace ez
