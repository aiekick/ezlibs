#include <TestEzMesh.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezMesh/normals.hpp>

#include <cmath>
#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

namespace {

// a vertex at a place, its normal given (none : 0)
void addVertex(std::vector<float>& aoVertices, float aX, float aY, float aZ, float aNx = 0.0f, float aNy = 0.0f, float aNz = 0.0f) {
    const float vertex[9] = {aX, aY, aZ, aNx, aNy, aNz, 0.0f, 0.0f, 0.0f};
    aoVertices.insert(aoVertices.end(), vertex, vertex + 9);
}

bool normalIs(const std::vector<float>& aVertices, size_t aVertex, float aNx, float aNy, float aNz) {
    const float* pNormal = &aVertices[(aVertex * ez::mesh::kFloatsPerVertex) + 3U];
    return (std::fabs(pNormal[0] - aNx) < 1e-5f) && (std::fabs(pNormal[1] - aNy) < 1e-5f) && (std::fabs(pNormal[2] - aNz) < 1e-5f);
}

// a fold of 90 degrees along the y axis : a triangle in the plane z = 0 (normal +z), one in the plane x = 0 (normal +x),
// the edge (0,0,0) (0,1,0) shared : the vertices 0 1 3 4 are on it, 2 and 5 off it
std::vector<float> fold(float aShift = 0.0f) {
    std::vector<float> vertices;
    addVertex(vertices, 0.0f, 0.0f, 0.0f);
    addVertex(vertices, 0.0f, 1.0f, 0.0f);
    addVertex(vertices, -1.0f, 0.0f, 0.0f);
    addVertex(vertices, aShift, 0.0f, aShift);
    addVertex(vertices, aShift, 1.0f, aShift);
    addVertex(vertices, 0.0f, 0.0f, 1.0f);
    return vertices;
}

ez::mesh::Normals::Settings settings(bool aSmooth, double aAngle, double aWeld) {
    ez::mesh::Normals::Settings res;
    res.smooth = aSmooth;
    res.angle = aAngle;
    res.weld = aWeld;
    return res;
}

}  // namespace

// flat : each vertex takes the normal of its triangle, by the order of its vertices
bool TestEzMeshNormals_FlatTakesItsTriangle() {
    auto vertices = fold();
    ez::mesh::Normals::make(vertices, settings(false, 180.0, 0.00001));
    for (size_t vertexIdx = 0U; vertexIdx < 3U; ++vertexIdx) {
        CTEST_ASSERT(normalIs(vertices, vertexIdx, 0.0f, 0.0f, 1.0f));
        CTEST_ASSERT(normalIs(vertices, vertexIdx + 3U, 1.0f, 0.0f, 0.0f));
    }
    return true;
}

// smooth : a vertex on the shared edge takes the normals of both triangles, weighed by their areas ; the others their own
bool TestEzMeshNormals_SmoothWeighsByArea() {
    auto vertices = fold();
    ez::mesh::Normals::make(vertices, ez::mesh::Normals::Settings());
    const float half = std::sqrt(0.5f);
    CTEST_ASSERT(normalIs(vertices, 0U, half, 0.0f, half));
    CTEST_ASSERT(normalIs(vertices, 1U, half, 0.0f, half));
    CTEST_ASSERT(normalIs(vertices, 3U, half, 0.0f, half));
    CTEST_ASSERT(normalIs(vertices, 4U, half, 0.0f, half));
    CTEST_ASSERT(normalIs(vertices, 2U, 0.0f, 0.0f, 1.0f));
    CTEST_ASSERT(normalIs(vertices, 5U, 1.0f, 0.0f, 0.0f));
    // the second triangle twice as large : it weighs twice
    std::vector<float> uneven;
    addVertex(uneven, 0.0f, 0.0f, 0.0f);
    addVertex(uneven, 0.0f, 1.0f, 0.0f);
    addVertex(uneven, -1.0f, 0.0f, 0.0f);
    addVertex(uneven, 0.0f, 0.0f, 0.0f);
    addVertex(uneven, 0.0f, 1.0f, 0.0f);
    addVertex(uneven, 0.0f, 0.0f, 2.0f);
    ez::mesh::Normals::make(uneven, ez::mesh::Normals::Settings());
    const float length = std::sqrt(5.0f);
    CTEST_ASSERT(normalIs(uneven, 0U, 2.0f / length, 0.0f, 1.0f / length));
    return true;
}

// a triangle turned more than the angle from a vertex's own is left out : the edge stays sharp
bool TestEzMeshNormals_AngleKeepsAnEdgeSharp() {
    auto vertices = fold();
    ez::mesh::Normals::make(vertices, settings(true, 45.0, 0.00001));
    CTEST_ASSERT(normalIs(vertices, 0U, 0.0f, 0.0f, 1.0f));
    CTEST_ASSERT(normalIs(vertices, 3U, 1.0f, 0.0f, 0.0f));
    // 90 degrees is within 90
    auto within = fold();
    ez::mesh::Normals::make(within, settings(true, 90.0, 0.00001));
    const float half = std::sqrt(0.5f);
    CTEST_ASSERT(normalIs(within, 0U, half, 0.0f, half));
    return true;
}

// vertices closer than the weld are one place : a fold whose two sides do not quite meet is smooth all the same,
// until the weld is smaller than the gap
bool TestEzMeshNormals_WeldJoinsCloseVertices() {
    auto close = fold(1e-6f);
    ez::mesh::Normals::make(close, ez::mesh::Normals::Settings());
    const float half = std::sqrt(0.5f);
    CTEST_ASSERT(normalIs(close, 0U, half, 0.0f, half));
    auto apart = fold(1e-6f);
    ez::mesh::Normals::make(apart, settings(true, 180.0, 1e-9));
    CTEST_ASSERT(normalIs(apart, 0U, 0.0f, 0.0f, 1.0f));
    CTEST_ASSERT(normalIs(apart, 3U, 1.0f, 0.0f, 0.0f));
    return true;
}

// a triangle is turned to the side its vertices' normals were, whatever the order of its vertices
bool TestEzMeshNormals_TurnedToTheGivenNormals() {
    std::vector<float> vertices;
    addVertex(vertices, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    addVertex(vertices, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    addVertex(vertices, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);  // clockwise seen from +z
    ez::mesh::Normals::make(vertices, settings(false, 180.0, 0.00001));
    CTEST_ASSERT(normalIs(vertices, 0U, 0.0f, 0.0f, 1.0f));
    return true;
}

// a triangle of no area keeps the normals it had
bool TestEzMeshNormals_NoAreaKeepsItsNormal() {
    std::vector<float> vertices;
    addVertex(vertices, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    addVertex(vertices, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    addVertex(vertices, 2.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    ez::mesh::Normals::make(vertices, ez::mesh::Normals::Settings());
    CTEST_ASSERT(normalIs(vertices, 1U, 1.0f, 0.0f, 0.0f));
    ez::mesh::Normals::make(vertices, settings(false, 180.0, 0.00001));
    CTEST_ASSERT(normalIs(vertices, 2U, 1.0f, 0.0f, 0.0f));
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzMeshNormals(const std::string& vTest) {
    IfTestExist(TestEzMeshNormals_FlatTakesItsTriangle);
    else IfTestExist(TestEzMeshNormals_SmoothWeighsByArea);
    else IfTestExist(TestEzMeshNormals_AngleKeepsAnEdgeSharp);
    else IfTestExist(TestEzMeshNormals_WeldJoinsCloseVertices);
    else IfTestExist(TestEzMeshNormals_TurnedToTheGivenNormals);
    else IfTestExist(TestEzMeshNormals_NoAreaKeepsItsNormal);
    return false;
}
