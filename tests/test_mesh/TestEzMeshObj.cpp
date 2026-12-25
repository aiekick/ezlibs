#include <TestEzMesh.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezMesh/ezMesh.hpp>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

namespace {

bool near(float aValue, float aExpected) {
    return std::fabs(aValue - aExpected) < 1e-5f;
}

// a value of a vertex : 0 1 2 its position, 3 4 5 its normal, 6 7 8 its color
float at(const ez::mesh::Mesh& aMesh, size_t aVertex, size_t aFloat) {
    return aMesh.vertices[(aVertex * ez::mesh::kFloatsPerVertex) + aFloat];
}

bool positionIs(const ez::mesh::Mesh& aMesh, size_t aVertex, float aX, float aY, float aZ) {
    return near(at(aMesh, aVertex, 0U), aX) && near(at(aMesh, aVertex, 1U), aY) && near(at(aMesh, aVertex, 2U), aZ);
}

bool normalIs(const ez::mesh::Mesh& aMesh, size_t aVertex, float aX, float aY, float aZ) {
    return near(at(aMesh, aVertex, 3U), aX) && near(at(aMesh, aVertex, 4U), aY) && near(at(aMesh, aVertex, 5U), aZ);
}

bool colorIs(const ez::mesh::Mesh& aMesh, size_t aVertex, float aR, float aG, float aB) {
    return near(at(aMesh, aVertex, 6U), aR) && near(at(aMesh, aVertex, 7U), aG) && near(at(aMesh, aVertex, 8U), aB);
}

}  // namespace

// a triangle : its three vertices, its normals made (the file gives none), black
bool TestEzMeshObj_Triangle() {
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Obj::read("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", mesh, error));
    CTEST_ASSERT(mesh.getVertexCount() == 3U);
    CTEST_ASSERT(mesh.getTriangleCount() == 1U);
    CTEST_ASSERT(positionIs(mesh, 1U, 1.0f, 0.0f, 0.0f));
    CTEST_ASSERT(mesh.normalsMade);
    for (size_t vertexIdx = 0U; vertexIdx < 3U; ++vertexIdx) {
        CTEST_ASSERT(normalIs(mesh, vertexIdx, 0.0f, 0.0f, 1.0f));
        CTEST_ASSERT(colorIs(mesh, vertexIdx, 0.0f, 0.0f, 0.0f));
    }
    return true;
}

// a polygon is a fan from its first corner
bool TestEzMeshObj_PolygonIsAFan() {
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Obj::read("v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n", mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 2U);
    CTEST_ASSERT(positionIs(mesh, 3U, 0.0f, 0.0f, 0.0f));
    CTEST_ASSERT(positionIs(mesh, 4U, 1.0f, 1.0f, 0.0f));
    CTEST_ASSERT(positionIs(mesh, 5U, 0.0f, 1.0f, 0.0f));
    return true;
}

// the normals the file gives are kept ; the indices count from 1, or back from the last one read when negative ;
// v//vn and v/vt/vn
bool TestEzMeshObj_GivenNormalsAndNegativeIndices() {
    const char* const text =
        "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
        "vt 0 0\nvt 1 0\nvt 0 1\n"
        "vn 0 0 -1\n"
        "f -3//1 -2//1 -1//1\n"
        "f 1/1/-1 2/2/1 3/3/1\n";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Obj::read(text, mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 2U);
    CTEST_ASSERT(!mesh.normalsMade);
    for (size_t vertexIdx = 0U; vertexIdx < 6U; ++vertexIdx) {
        CTEST_ASSERT(normalIs(mesh, vertexIdx, 0.0f, 0.0f, -1.0f));
    }
    CTEST_ASSERT(positionIs(mesh, 2U, 0.0f, 1.0f, 0.0f));
    // a corner without its normal : all of them made
    CTEST_ASSERT(ez::mesh::Obj::read("v 0 0 0\nv 1 0 0\nv 0 1 0\nvn 0 0 -1\nf 1//1 2 3//1\n", mesh, error));
    CTEST_ASSERT(mesh.normalsMade);
    CTEST_ASSERT(normalIs(mesh, 1U, 0.0f, 0.0f, -1.0f));  // turned to the side the given ones say
    return true;
}

// a vertex line with a color gives it to its vertex ; a vertex without one is black
bool TestEzMeshObj_VertexColors() {
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Obj::read("v 0 0 0 1 0 0\nv 1 0 0 0 1 0\nv 0 1 0\nf 1 2 3\n", mesh, error));
    CTEST_ASSERT(colorIs(mesh, 0U, 1.0f, 0.0f, 0.0f));
    CTEST_ASSERT(colorIs(mesh, 1U, 0.0f, 1.0f, 0.0f));
    CTEST_ASSERT(colorIs(mesh, 2U, 0.0f, 0.0f, 0.0f));
    return true;
}

// comments, windows lines, and what the reader does not keep are read past
bool TestEzMeshObj_ReadPast() {
    const char* const text =
        "# a comment\r\n"
        "mtllib a.mtl\r\n"
        "o object\r\n"
        "g group\r\n"
        "v 0 0 0 # its comment\r\n"
        "v 1 0 0\r\n"
        "v 0 1 0\r\n"
        "vt 0.5 0.5\r\n"
        "usemtl red\r\n"
        "s off\r\n"
        "l 1 2\r\n"
        "\r\n"
        "   f 1 2 3   \r\n"
        "f 1 2 3";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Obj::read(text, mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 2U);
    return true;
}

// what is wrong is said with its line, nothing read
bool TestEzMeshObj_Errors() {
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(!ez::mesh::Obj::read("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 4\n", mesh, error));
    CTEST_ASSERT((error.line == 4U) && (error.message.find("vertex 4") != std::string::npos));
    CTEST_ASSERT(!ez::mesh::Obj::read("v 0 0 0\nv 1 0\n", mesh, error));
    CTEST_ASSERT(error.line == 2U);
    CTEST_ASSERT(!ez::mesh::Obj::read("v 0 a 0\n", mesh, error));
    CTEST_ASSERT(error.line == 1U);
    CTEST_ASSERT(!ez::mesh::Obj::read("v 0 0 0\nv 1 0 0\nf 1 2\n", mesh, error));
    CTEST_ASSERT(error.line == 3U);
    CTEST_ASSERT(!ez::mesh::Obj::read("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 0\n", mesh, error));
    CTEST_ASSERT(!ez::mesh::Obj::read("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3x\n", mesh, error));
    CTEST_ASSERT(!ez::mesh::Obj::read("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1//2 2//2 3//2\n", mesh, error));
    CTEST_ASSERT(error.message.find("normal 2") != std::string::npos);
    return true;
}

// a file read by the reader of its extension ; a file not there, or of an extension not read, is said
bool TestEzMeshObj_Files() {
    const std::string path = "TestEzMeshObj_Files.OBJ";
    {
        std::ofstream file(path, std::ios::out | std::ios::binary);
        file << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    }
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::readFile(path, mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 1U);
    std::remove(path.c_str());
    CTEST_ASSERT(!ez::mesh::readFile(path, mesh, error));
    CTEST_ASSERT(error.message.find(path) != std::string::npos);
    CTEST_ASSERT(!ez::mesh::readFile("model.stl", mesh, error));
    CTEST_ASSERT(error.message.find(".stl") != std::string::npos);
    CTEST_ASSERT(ez::mesh::extensionOf("a.dir/model") == "");
    return true;
}

// as a model : a mesh of each object for each way it draws, its vertices shared (a position with its normal), its
// indices as its corners say ; faces before any object are a first mesh ; each mesh with an instance of no move
bool TestEzMeshObj_ModelKeepsItsObjects() {
    const char* const text =
        "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
        "vn 0 0 1\nvn 0 0 -1\n"
        "f 1 2 3\n"
        "o quad\n"
        "f 1//1 2//1 3//1 4//1\n"
        "f 1//2 3//2 2//2\n"
        "o wire\n"
        "l 1 2 3\n"
        "p 4\n";
    ez::mesh::Model model;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Obj::readModel(text, model, error));
    CTEST_ASSERT((model.meshes.size() == 4U) && (model.instances.size() == 4U));
    const auto& first = model.meshes[0];
    CTEST_ASSERT(first.name.empty() && (first.primitive == ez::mesh::Primitive::Triangles) && (first.getVertexCount() == 3U));
    CTEST_ASSERT(first.normalsMade);
    const auto& quad = model.meshes[1];
    CTEST_ASSERT((quad.name == "quad") && (quad.indices == std::vector<uint32_t>({0U, 1U, 2U, 0U, 2U, 3U, 4U, 5U, 6U})));
    CTEST_ASSERT(quad.getVertexCount() == 7U);  // the same positions with another normal are other vertices
    CTEST_ASSERT(!quad.normalsMade && (quad.getTriangleCount() == 3U));
    const auto& lines = model.meshes[2];
    CTEST_ASSERT((lines.name == "wire") && (lines.primitive == ez::mesh::Primitive::Lines));
    CTEST_ASSERT(lines.indices == std::vector<uint32_t>({0U, 1U, 1U, 2U}));
    CTEST_ASSERT(!lines.normalsMade && (lines.getTriangleCount() == 0U));  // no normal made for lines
    CTEST_ASSERT((lines.vertices[3] == 0.0f) && (lines.vertices[4] == 0.0f) && (lines.vertices[5] == 0.0f));
    const auto& points = model.meshes[3];
    CTEST_ASSERT((points.primitive == ez::mesh::Primitive::Points) && (points.indices == std::vector<uint32_t>({0U})));
    for (const auto& instance : model.instances) {
        CTEST_ASSERT(instance.matrix == ez::mesh::identityMatrix());
    }
    CTEST_ASSERT(model.getTriangleCount() == 4U);
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzMeshObj(const std::string& vTest) {
    IfTestExist(TestEzMeshObj_Triangle);
    else IfTestExist(TestEzMeshObj_PolygonIsAFan);
    else IfTestExist(TestEzMeshObj_GivenNormalsAndNegativeIndices);
    else IfTestExist(TestEzMeshObj_VertexColors);
    else IfTestExist(TestEzMeshObj_ReadPast);
    else IfTestExist(TestEzMeshObj_Errors);
    else IfTestExist(TestEzMeshObj_Files);
    else IfTestExist(TestEzMeshObj_ModelKeepsItsObjects);
    return false;
}
