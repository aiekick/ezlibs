#include <TestEzMesh.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezMesh/ezMesh.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

namespace {

bool near(float aValue, float aExpected) {
    return std::fabs(aValue - aExpected) < 1e-5f;
}

float at(const ez::mesh::Mesh& aMesh, size_t aVertex, size_t aFloat) {
    return aMesh.vertices[(aVertex * ez::mesh::kFloatsPerVertex) + aFloat];
}

std::vector<uint8_t> bytesOf(const std::string& aText) {
    return std::vector<uint8_t>(aText.begin(), aText.end());
}

// a value written in the bytes, in the order of its endian
template <typename T>
void put(std::vector<uint8_t>& aoBytes, T aValue, bool aBigEndian) {
    uint8_t raw[sizeof(T)];
    std::memcpy(raw, &aValue, sizeof(T));
    for (size_t byteIdx = 0U; byteIdx < sizeof(T); ++byteIdx) {
        aoBytes.push_back(raw[aBigEndian ? (sizeof(T) - 1U - byteIdx) : byteIdx]);
    }
}

// a square of two triangles, in binary : float x y z, uchar red green blue, a list of int indices
std::vector<uint8_t> binarySquare(bool aBigEndian) {
    auto bytes = bytesOf(std::string("ply\nformat ") + (aBigEndian ? "binary_big_endian" : "binary_little_endian") +
        " 1.0\n"
        "element vertex 4\nproperty float x\nproperty float y\nproperty float z\n"
        "property uchar red\nproperty uchar green\nproperty uchar blue\n"
        "element face 1\nproperty list uchar int vertex_indices\nend_header\n");
    const float positions[4][3] = {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}};
    for (size_t vertexIdx = 0U; vertexIdx < 4U; ++vertexIdx) {
        for (size_t axis = 0U; axis < 3U; ++axis) {
            put(bytes, positions[vertexIdx][axis], aBigEndian);
        }
        put(bytes, static_cast<uint8_t>(255U), aBigEndian);
        put(bytes, static_cast<uint8_t>(vertexIdx * 51U), aBigEndian);
        put(bytes, static_cast<uint8_t>(0U), aBigEndian);
    }
    put(bytes, static_cast<uint8_t>(4U), aBigEndian);
    for (int32_t index = 0; index < 4; ++index) {
        put(bytes, index, aBigEndian);
    }
    return bytes;
}

}  // namespace

// an ascii file : its positions, its normals and its colors (bytes made 0 to 1), a quad as two triangles
bool TestEzMeshPly_Ascii() {
    const char* const text =
        "ply\n"
        "format ascii 1.0\n"
        "comment made by a test\n"
        "element vertex 4\n"
        "property float x\nproperty float y\nproperty float z\n"
        "property float nx\nproperty float ny\nproperty float nz\n"
        "property uchar red\nproperty uchar green\nproperty uchar blue\n"
        "element face 1\n"
        "property list uchar int vertex_indices\n"
        "end_header\n"
        "0 0 0 0 0 1 255 0 0\n"
        "1 0 0 0 0 1 0 255 0\n"
        "1 1 0 0 0 1 0 0 255\n"
        "0 1 0 0 0 1 255 255 255\n"
        "4 0 1 2 3\n";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Ply::read(bytesOf(text), mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 2U);
    CTEST_ASSERT(!mesh.normalsMade);
    CTEST_ASSERT(near(at(mesh, 1U, 0U), 1.0f) && near(at(mesh, 2U, 1U), 1.0f));
    CTEST_ASSERT(near(at(mesh, 0U, 5U), 1.0f));
    CTEST_ASSERT(near(at(mesh, 0U, 6U), 1.0f) && near(at(mesh, 1U, 7U), 1.0f) && near(at(mesh, 2U, 8U), 1.0f));
    CTEST_ASSERT(near(at(mesh, 5U, 6U), 1.0f) && near(at(mesh, 5U, 7U), 1.0f));  // the fourth vertex, white
    return true;
}

// the same square in little and in big endian : the same mesh ; no normal given, all of them made
bool TestEzMeshPly_BinaryBothEndians() {
    ez::mesh::Mesh little;
    ez::mesh::Mesh big;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Ply::read(binarySquare(false), little, error));
    CTEST_ASSERT(ez::mesh::Ply::read(binarySquare(true), big, error));
    CTEST_ASSERT(little.getTriangleCount() == 2U);
    CTEST_ASSERT(little.vertices == big.vertices);
    CTEST_ASSERT(little.normalsMade);
    CTEST_ASSERT(near(at(little, 4U, 0U), 1.0f) && near(at(little, 4U, 1U), 1.0f));
    CTEST_ASSERT(near(at(little, 4U, 7U), 102.0f / 255.0f));
    CTEST_ASSERT(near(at(little, 0U, 5U), 1.0f));
    return true;
}

// the properties and elements it does not keep are read past, in ascii and in binary
bool TestEzMeshPly_ReadPast() {
    const char* const text =
        "ply\nformat ascii 1.0\n"
        "obj_info a scan\n"
        "element vertex 3\nproperty double x\nproperty float confidence\nproperty double y\nproperty double z\n"
        "element face 1\nproperty uchar flags\nproperty list uchar uint vertex_index\nproperty list uchar float texcoord\n"
        "element edge 1\nproperty int vertex1\nproperty int vertex2\n"
        "end_header\n"
        "0 0.5 0 0\n1 0.5 0 0\n0 0.5 1 0\n"
        "7 3 0 1 2 6 0 0 1 0 0 1\n"
        "0 1\n";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Ply::read(bytesOf(text), mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 1U);
    CTEST_ASSERT(near(at(mesh, 2U, 1U), 1.0f));
    std::vector<uint8_t> bytes = bytesOf(
        "ply\nformat binary_little_endian 1.0\n"
        "element vertex 3\nproperty float x\nproperty short extra\nproperty float y\nproperty float z\n"
        "element face 1\nproperty list uchar int vertex_indices\nend_header\n");
    const float positions[3][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}};
    for (size_t vertexIdx = 0U; vertexIdx < 3U; ++vertexIdx) {
        put(bytes, positions[vertexIdx][0], false);
        put(bytes, static_cast<int16_t>(-7), false);
        put(bytes, positions[vertexIdx][1], false);
        put(bytes, 0.0f, false);
    }
    put(bytes, static_cast<uint8_t>(3U), false);
    for (int32_t index = 0; index < 3; ++index) {
        put(bytes, index, false);
    }
    CTEST_ASSERT(ez::mesh::Ply::read(bytes, mesh, error));
    CTEST_ASSERT(near(at(mesh, 2U, 1U), 1.0f) && near(at(mesh, 1U, 0U), 1.0f));
    return true;
}

// what is wrong is said : its line in ascii, its byte in binary
bool TestEzMeshPly_Errors() {
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(!ez::mesh::Ply::read(bytesOf("solid cube\n"), mesh, error));
    CTEST_ASSERT(error.line == 1U);
    CTEST_ASSERT(!ez::mesh::Ply::read(bytesOf("ply\nformat ascii 1.0\nelement vertex 1\n"), mesh, error));
    CTEST_ASSERT(error.message.find("end_header") != std::string::npos);
    CTEST_ASSERT(!ez::mesh::Ply::read(bytesOf("ply\nformat binary_middle_endian 1.0\nend_header\n"), mesh, error));
    CTEST_ASSERT(error.line == 2U);
    CTEST_ASSERT(!ez::mesh::Ply::read(bytesOf("ply\nformat ascii 1.0\nelement vertex 1\nproperty half x\nend_header\n"), mesh, error));
    CTEST_ASSERT(!ez::mesh::Ply::read(bytesOf("ply\nformat ascii 1.0\nelement vertex 1\nproperty float x\nend_header\n0\n"), mesh, error));
    CTEST_ASSERT(error.message.find("x y z") != std::string::npos);
    const char* const outOfRange =
        "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\n"
        "element face 1\nproperty list uchar int vertex_indices\nend_header\n"
        "0 0 0\n1 0 0\n0 1 0\n3 0 1 3\n";
    CTEST_ASSERT(!ez::mesh::Ply::read(bytesOf(outOfRange), mesh, error));
    CTEST_ASSERT((error.line == 13U) && (error.message.find("vertex 3") != std::string::npos));
    auto cut = binarySquare(false);
    cut.resize(cut.size() - 5U);
    CTEST_ASSERT(!ez::mesh::Ply::read(cut, mesh, error));
    CTEST_ASSERT((error.offset > 0U) && (error.message.find("face") != std::string::npos));
    return true;
}

// as a model : its vertices as they are, a mesh of its faces and a mesh of its edges ; a cloud of points alone is a
// mesh of points ; normals made for the faces only
bool TestEzMeshPly_ModelKeepsItsVertices() {
    const char* const text =
        "ply\nformat ascii 1.0\n"
        "element vertex 5\nproperty float x\nproperty float y\nproperty float z\n"
        "element face 1\nproperty list uchar int vertex_indices\n"
        "element edge 2\nproperty int vertex1\nproperty int vertex2\n"
        "end_header\n"
        "0 0 0\n1 0 0\n1 1 0\n0 1 0\n5 5 5\n"
        "4 0 1 2 3\n"
        "0 1\n1 2\n";
    ez::mesh::Model model;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Ply::readModel(bytesOf(text), model, error));
    CTEST_ASSERT((model.meshes.size() == 2U) && (model.instances.size() == 2U));
    const auto& faces = model.meshes[0];
    CTEST_ASSERT((faces.primitive == ez::mesh::Primitive::Triangles) && (faces.getVertexCount() == 5U));
    CTEST_ASSERT(faces.indices == std::vector<uint32_t>({0U, 1U, 2U, 0U, 2U, 3U}));
    CTEST_ASSERT(faces.normalsMade && near(faces.vertices[5], 1.0f));
    const auto& edges = model.meshes[1];
    CTEST_ASSERT((edges.primitive == ez::mesh::Primitive::Lines) && (edges.indices == std::vector<uint32_t>({0U, 1U, 1U, 2U})));
    CTEST_ASSERT((!edges.normalsMade) && (edges.vertices[5] == 0.0f));
    const char* const cloud =
        "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nend_header\n"
        "0 0 0\n1 0 0\n0 1 0\n";
    CTEST_ASSERT(ez::mesh::Ply::readModel(bytesOf(cloud), model, error));
    CTEST_ASSERT((model.meshes.size() == 1U) && (model.meshes[0].primitive == ez::mesh::Primitive::Points) && model.meshes[0].indices.empty());
    CTEST_ASSERT(model.getTriangleCount() == 0U);
    return true;
}

// the texture coordinates of its vertices, by the names a file may give them (u v, s t, texture_u texture_v...) ;
// none without them
bool TestEzMeshPly_ModelKeepsItsUvs() {
    const char* const names[4][2] = {{"u", "v"}, {"s", "t"}, {"texture_u", "texture_v"}, {"texture_s", "texture_t"}};
    for (const auto& pair : names) {
        const std::string text = std::string("ply\nformat ascii 1.0\n") +
            "element vertex 3\nproperty float x\nproperty float y\nproperty float z\nproperty float " + pair[0] + "\nproperty float " + pair[1] +
            "\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n"
            "0 0 0 0 0\n1 0 0 1 0\n0 1 0 0.25 0.75\n3 0 1 2\n";
        ez::mesh::Model model;
        ez::mesh::Error error;
        CTEST_ASSERT(ez::mesh::Ply::readModel(bytesOf(text.c_str()), model, error));
        const auto& faces = model.meshes[0];
        CTEST_ASSERT(faces.uvs.size() == 6U);
        CTEST_ASSERT(near(faces.uvs[2], 1.0f) && near(faces.uvs[4], 0.25f) && near(faces.uvs[5], 0.75f));
    }
    const char* const bare =
        "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nproperty float u\nend_header\n"
        "0 0 0 1\n1 0 0 1\n0 1 0 1\n";
    ez::mesh::Model model;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Ply::readModel(bytesOf(bare), model, error));
    CTEST_ASSERT(model.meshes[0].uvs.empty());  // an u without its v is no uv
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzMeshPly(const std::string& vTest) {
    IfTestExist(TestEzMeshPly_Ascii);
    else IfTestExist(TestEzMeshPly_BinaryBothEndians);
    else IfTestExist(TestEzMeshPly_ReadPast);
    else IfTestExist(TestEzMeshPly_Errors);
    else IfTestExist(TestEzMeshPly_ModelKeepsItsVertices);
    else IfTestExist(TestEzMeshPly_ModelKeepsItsUvs);
    return false;
}
