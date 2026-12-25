#include <TestEzMesh.h>

#include <ezlibs/ezBase64.hpp>
#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezMesh/ezMesh.hpp>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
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

bool triple(const ez::mesh::Mesh& aMesh, size_t aVertex, size_t aFirst, float aX, float aY, float aZ) {
    return near(at(aMesh, aVertex, aFirst), aX) && near(at(aMesh, aVertex, aFirst + 1U), aY) && near(at(aMesh, aVertex, aFirst + 2U), aZ);
}

// the binary data of a test file : values appended, each run starting on 4 bytes
class Bin {
public:
    size_t addFloats(const std::vector<float>& aValues) {
        return add(aValues.data(), aValues.size() * sizeof(float));
    }
    size_t addShorts(const std::vector<uint16_t>& aValues) {
        return add(aValues.data(), aValues.size() * sizeof(uint16_t));
    }
    size_t addBytes(const std::vector<uint8_t>& aValues) {
        return add(aValues.data(), aValues.size());
    }
    const std::vector<uint8_t>& bytes() const {
        return m_bytes;
    }
    std::string dataUri() const {
        return "data:application/octet-stream;base64," + ez::base64::encode(m_bytes);
    }

private:
    size_t add(const void* apData, size_t aSize) {
        while ((m_bytes.size() % 4U) != 0U) {
            m_bytes.push_back(0U);
        }
        const size_t offset = m_bytes.size();
        const auto* pBytes = static_cast<const uint8_t*>(apData);
        m_bytes.insert(m_bytes.end(), pBytes, pBytes + aSize);
        return offset;
    }
    std::vector<uint8_t> m_bytes;
};

std::string number(size_t aValue) {
    return std::to_string(aValue);
}

// a buffer view on the whole buffer 0, and an accessor on it at an offset
std::string accessor(size_t aOffset, size_t aCount, int32_t aComponentType, const char* apType, bool aNormalized = false) {
    return "{\"bufferView\":0,\"byteOffset\":" + number(aOffset) + ",\"count\":" + number(aCount) + ",\"componentType\":" + std::to_string(aComponentType) +
        ",\"type\":\"" + apType + "\"" + (aNormalized ? ",\"normalized\":true" : "") + "}";
}

// a file of one mesh, its buffer in a data uri : its accessors, its primitives, its nodes and scene
std::string gltfOf(const Bin& aBin, const std::string& aAccessors, const std::string& aPrimitives, const std::string& aRest = "") {
    return "{\"asset\":{\"version\":\"2.0\"},"
           "\"buffers\":[{\"uri\":\"" +
        aBin.dataUri() + "\",\"byteLength\":" + number(aBin.bytes().size()) +
        "}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":" +
        number(aBin.bytes().size()) + "}],\"accessors\":[" + aAccessors + "],\"meshes\":[{\"primitives\":[" + aPrimitives + "]}]" + aRest + "}";
}

std::vector<uint8_t> bytesOf(const std::string& aText) {
    return std::vector<uint8_t>(aText.begin(), aText.end());
}

bool readText(const std::string& aText, ez::mesh::Mesh& aoMesh, ez::mesh::Error& aoError) {
    return ez::mesh::Gltf::read(bytesOf(aText), "", aoMesh, aoError);
}

// a triangle of the plane z = 0, counter clockwise seen from +z
const std::vector<float> kTriangle = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};

}  // namespace

// a triangle in a data uri : its vertices, its normals made (none given), black (no material)
bool TestEzMeshGltf_Triangle() {
    Bin bin;
    const auto positions = bin.addFloats(kTriangle);
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(readText(gltfOf(bin, accessor(positions, 3U, 5126, "VEC3"), "{\"attributes\":{\"POSITION\":0}}"), mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 1U);
    CTEST_ASSERT(mesh.normalsMade);
    CTEST_ASSERT(triple(mesh, 1U, 0U, 1.0f, 0.0f, 0.0f));
    CTEST_ASSERT(triple(mesh, 2U, 3U, 0.0f, 0.0f, 1.0f));
    CTEST_ASSERT(triple(mesh, 0U, 6U, 0.0f, 0.0f, 0.0f));
    return true;
}

// a quad by its indices (unsigned shorts), its normals given, its colors in normalized bytes
bool TestEzMeshGltf_IndexedNormalsColors() {
    Bin bin;
    const auto positions = bin.addFloats({0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f});
    const auto normals = bin.addFloats({0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f});
    const auto colors = bin.addBytes({255U, 0U, 0U, 255U, 0U, 255U, 0U, 255U, 0U, 0U, 255U, 255U, 51U, 102U, 153U, 255U});
    const auto indices = bin.addShorts({0U, 1U, 2U, 0U, 2U, 3U});
    const auto accessors = accessor(positions, 4U, 5126, "VEC3") + "," + accessor(normals, 4U, 5126, "VEC3") + "," + accessor(colors, 4U, 5121, "VEC4", true) +
        "," + accessor(indices, 6U, 5123, "SCALAR");
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(readText(gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"COLOR_0\":2},\"indices\":3}"), mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 2U);
    CTEST_ASSERT(!mesh.normalsMade);
    CTEST_ASSERT(triple(mesh, 4U, 0U, 1.0f, 1.0f, 0.0f));
    CTEST_ASSERT(triple(mesh, 0U, 6U, 1.0f, 0.0f, 0.0f));
    CTEST_ASSERT(triple(mesh, 5U, 6U, 0.2f, 0.4f, 0.6f));
    return true;
}

// the mesh placed by its node and its parents : a rotation of 90 degrees around z, then a scale of 2 and a move ; the
// given normals turned with it ; a node given by its matrix
bool TestEzMeshGltf_NodeTransforms() {
    Bin bin;
    const auto positions = bin.addFloats(kTriangle);
    const auto normals = bin.addFloats({1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f});
    const auto accessors = accessor(positions, 3U, 5126, "VEC3") + "," + accessor(normals, 3U, 5126, "VEC3");
    const std::string half = std::to_string(std::sqrt(0.5));
    const std::string nodes =
        ",\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
        "\"nodes\":[{\"translation\":[10,0,0],\"scale\":[2,2,2],\"children\":[1]},{\"rotation\":[0,0," +
        half + "," + half + "],\"mesh\":0}]";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(readText(gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0,\"NORMAL\":1}}", nodes), mesh, error));
    CTEST_ASSERT(triple(mesh, 0U, 0U, 10.0f, 0.0f, 0.0f));
    CTEST_ASSERT(triple(mesh, 1U, 0U, 10.0f, 2.0f, 0.0f));
    CTEST_ASSERT(triple(mesh, 2U, 0U, 8.0f, 0.0f, 0.0f));
    CTEST_ASSERT(triple(mesh, 0U, 3U, 0.0f, 1.0f, 0.0f));
    // a matrix, by columns : a move of 5 along z
    const std::string byMatrix = ",\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"matrix\":[1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,5,1],\"mesh\":0}]";
    CTEST_ASSERT(readText(gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0,\"NORMAL\":1}}", byMatrix), mesh, error));
    CTEST_ASSERT(triple(mesh, 1U, 0U, 1.0f, 0.0f, 5.0f));
    return true;
}

// a mirror keeps the outside out : the order of the triangles turned back, the given normals the right way
bool TestEzMeshGltf_MirrorKeepsTheOutside() {
    Bin bin;
    const auto positions = bin.addFloats(kTriangle);
    const auto normals = bin.addFloats({0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f});
    const std::string mirror = ",\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"scale\":[-1,1,1],\"mesh\":0}]";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(readText(gltfOf(bin, accessor(positions, 3U, 5126, "VEC3"), "{\"attributes\":{\"POSITION\":0}}", mirror), mesh, error));
    CTEST_ASSERT(triple(mesh, 0U, 3U, 0.0f, 0.0f, 1.0f));  // made from the order : still +z
    CTEST_ASSERT(triple(mesh, 2U, 0U, -1.0f, 0.0f, 0.0f));
    const auto accessors = accessor(positions, 3U, 5126, "VEC3") + "," + accessor(normals, 3U, 5126, "VEC3");
    CTEST_ASSERT(readText(gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0,\"NORMAL\":1}}", mirror), mesh, error));
    CTEST_ASSERT(triple(mesh, 1U, 3U, 0.0f, 0.0f, 1.0f));
    return true;
}

// a strip and a fan unfolded, their triangles all facing the same way ; points and lines are no triangles
bool TestEzMeshGltf_StripAndFan() {
    Bin bin;
    const auto strip = bin.addFloats({0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f});
    const auto fan = bin.addFloats({0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f});
    const auto accessors = accessor(strip, 4U, 5126, "VEC3") + "," + accessor(fan, 4U, 5126, "VEC3");
    const std::string primitives =
        "{\"attributes\":{\"POSITION\":0},\"mode\":5},{\"attributes\":{\"POSITION\":1},\"mode\":6},{\"attributes\":{\"POSITION\":0},\"mode\":0},"
        "{\"attributes\":{\"POSITION\":0},\"mode\":1}";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(readText(gltfOf(bin, accessors, primitives), mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 4U);
    for (size_t vertexIdx = 0U; vertexIdx < 12U; ++vertexIdx) {
        CTEST_ASSERT(triple(mesh, vertexIdx, 3U, 0.0f, 0.0f, 1.0f));
    }
    return true;
}

// without COLOR_0, the base color of the material ; a material that says none is white ; no material, black
bool TestEzMeshGltf_MaterialColor() {
    Bin bin;
    const auto positions = bin.addFloats(kTriangle);
    const std::string materials = ",\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.5,0.25,1,1]}},{\"name\":\"plain\"}]";
    const std::string primitives =
        "{\"attributes\":{\"POSITION\":0},\"material\":0},{\"attributes\":{\"POSITION\":0},\"material\":1},{\"attributes\":{\"POSITION\":0}}";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(readText(gltfOf(bin, accessor(positions, 3U, 5126, "VEC3"), primitives, materials), mesh, error));
    CTEST_ASSERT(triple(mesh, 0U, 6U, 0.5f, 0.25f, 1.0f));
    CTEST_ASSERT(triple(mesh, 3U, 6U, 1.0f, 1.0f, 1.0f));
    CTEST_ASSERT(triple(mesh, 6U, 6U, 0.0f, 0.0f, 0.0f));
    return true;
}

// the first mesh of the scene, in the order of its nodes ; a file without scene : its first mesh
bool TestEzMeshGltf_FirstMeshOfTheScene() {
    Bin bin;
    const auto first = bin.addFloats(kTriangle);
    const auto second = bin.addFloats({0.0f, 0.0f, 7.0f, 1.0f, 0.0f, 7.0f, 0.0f, 1.0f, 7.0f});
    const auto accessors = accessor(first, 3U, 5126, "VEC3") + "," + accessor(second, 3U, 5126, "VEC3");
    std::string text = gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0}}",
        ",\"scenes\":[{\"nodes\":[2,1]}],\"nodes\":[{\"mesh\":0},{\"mesh\":1},{\"name\":\"empty\"}]");
    const std::string secondMesh = ",{\"primitives\":[{\"attributes\":{\"POSITION\":1}}]}]";
    text.replace(text.find("]}]") + 2U, 1U, secondMesh);
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(readText(text, mesh, error));
    CTEST_ASSERT(near(at(mesh, 0U, 2U), 7.0f));
    std::string noScene = gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0}}");
    noScene.replace(noScene.find("]}]") + 2U, 1U, secondMesh);
    CTEST_ASSERT(readText(noScene, mesh, error));
    CTEST_ASSERT(near(at(mesh, 0U, 2U), 0.0f));
    return true;
}

// a glb : its json chunk, its binary chunk the buffer without uri
bool TestEzMeshGltf_Glb() {
    Bin bin;
    const auto positions = bin.addFloats(kTriangle);
    std::string json = "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":" + number(bin.bytes().size()) +
        "}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":" + number(bin.bytes().size()) + "}],\"accessors\":[" + accessor(positions, 3U, 5126, "VEC3") +
        "],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}]}";
    while ((json.size() % 4U) != 0U) {
        json += ' ';
    }
    std::vector<uint8_t> glb;
    const auto put = [&glb](uint32_t aValue) {
        for (uint32_t shift = 0U; shift < 32U; shift += 8U) {
            glb.push_back(static_cast<uint8_t>((aValue >> shift) & 0xFFU));
        }
    };
    const auto total = static_cast<uint32_t>(12U + 8U + json.size() + 8U + bin.bytes().size());
    glb.insert(glb.end(), {'g', 'l', 'T', 'F'});
    put(2U);
    put(total);
    put(static_cast<uint32_t>(json.size()));
    put(0x4E4F534AU);
    glb.insert(glb.end(), json.begin(), json.end());
    put(static_cast<uint32_t>(bin.bytes().size()));
    put(0x004E4942U);
    glb.insert(glb.end(), bin.bytes().begin(), bin.bytes().end());
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Gltf::read(glb, "", mesh, error));
    CTEST_ASSERT(triple(mesh, 2U, 0U, 0.0f, 1.0f, 0.0f));
    glb.resize(30U);
    CTEST_ASSERT(!ez::mesh::Gltf::read(glb, "", mesh, error));
    return true;
}

// a .gltf and its .bin beside it, its uri escaped ; read by readFile through its extension
bool TestEzMeshGltf_BufferBeside() {
    Bin bin;
    const auto positions = bin.addFloats(kTriangle);
    {
        std::ofstream file("TestEzMeshGltf my data.bin", std::ios::out | std::ios::binary);
        file.write(reinterpret_cast<const char*>(bin.bytes().data()), static_cast<std::streamsize>(bin.bytes().size()));
    }
    std::string text = gltfOf(bin, accessor(positions, 3U, 5126, "VEC3"), "{\"attributes\":{\"POSITION\":0}}");
    text.replace(text.find("data:"), bin.dataUri().size(), "TestEzMeshGltf%20my%20data.bin");
    {
        std::ofstream file("TestEzMeshGltf_BufferBeside.gltf", std::ios::out | std::ios::binary);
        file << text;
    }
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::readFile("TestEzMeshGltf_BufferBeside.gltf", mesh, error));
    CTEST_ASSERT(mesh.getTriangleCount() == 1U);
    std::remove("TestEzMeshGltf my data.bin");
    CTEST_ASSERT(!ez::mesh::readFile("TestEzMeshGltf_BufferBeside.gltf", mesh, error));
    CTEST_ASSERT(error.message.find("my data.bin") != std::string::npos);
    std::remove("TestEzMeshGltf_BufferBeside.gltf");
    return true;
}

// what is wrong or not read is said, nothing read
bool TestEzMeshGltf_Errors() {
    Bin bin;
    const auto positions = bin.addFloats(kTriangle);
    const auto good = accessor(positions, 3U, 5126, "VEC3");
    const std::string primitive = "{\"attributes\":{\"POSITION\":0}}";
    ez::mesh::Mesh mesh;
    ez::mesh::Error error;
    CTEST_ASSERT(!readText("{\"asset\":}", mesh, error));
    CTEST_ASSERT((error.offset == 9U) && (error.message.find("json") != std::string::npos));
    CTEST_ASSERT(!readText(gltfOf(bin, good, primitive, ",\"extensionsRequired\":[\"KHR_draco_mesh_compression\"]"), mesh, error));
    CTEST_ASSERT(error.message.find("KHR_draco_mesh_compression") != std::string::npos);
    std::string sparse = good;
    sparse.insert(sparse.size() - 1U, ",\"sparse\":{\"count\":1}");
    CTEST_ASSERT(!readText(gltfOf(bin, sparse, primitive), mesh, error));
    CTEST_ASSERT(error.message.find("sparse") != std::string::npos);
    CTEST_ASSERT(!readText(gltfOf(bin, accessor(positions, 4U, 5126, "VEC3"), primitive), mesh, error));
    CTEST_ASSERT(error.message.find("past the end") != std::string::npos);
    CTEST_ASSERT(!readText(gltfOf(bin, good, "{\"attributes\":{\"NORMAL\":0}}"), mesh, error));
    CTEST_ASSERT(error.message.find("POSITION") != std::string::npos);
    CTEST_ASSERT(!readText(gltfOf(bin, good, "{\"attributes\":{\"POSITION\":0},\"mode\":1}"), mesh, error));
    CTEST_ASSERT(error.message.find("no triangle") != std::string::npos);
    CTEST_ASSERT(!readText("{\"asset\":{\"version\":\"2.0\"}}", mesh, error));
    CTEST_ASSERT(error.message.find("no mesh") != std::string::npos);
    const auto indices = bin.addShorts({0U, 1U, 3U, 0U});
    Bin withIndices = bin;
    CTEST_ASSERT(!readText(gltfOf(withIndices, good + "," + accessor(indices, 3U, 5123, "SCALAR"), "{\"attributes\":{\"POSITION\":0},\"indices\":1}"),
        mesh, error));
    CTEST_ASSERT(error.message.find("vertex 3") != std::string::npos);
    return true;
}

// as a model : a mesh of each primitive as it is (its mode, its indices, its vertices never moved), read once ; an
// instance of each node that carries it, its model matrix composed with its parents ; normals made for triangles only
bool TestEzMeshGltf_ModelKeepsItsMeshesAndTheirPlaces() {
    Bin bin;
    const auto positions = bin.addFloats({0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f});
    const auto indices = bin.addShorts({0U, 1U, 2U, 3U});
    const auto accessors = accessor(positions, 4U, 5126, "VEC3") + "," + accessor(indices, 4U, 5123, "SCALAR");
    const std::string primitives = "{\"attributes\":{\"POSITION\":0},\"indices\":1,\"mode\":5},{\"attributes\":{\"POSITION\":0},\"mode\":3}";
    const std::string nodes =
        ",\"scenes\":[{\"nodes\":[0]}],"
        "\"nodes\":[{\"translation\":[0,0,5],\"children\":[1,2]},{\"name\":\"left\",\"translation\":[-2,0,0],\"mesh\":0},"
        "{\"name\":\"right\",\"translation\":[2,0,0],\"mesh\":0}]";
    ez::mesh::Model model;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Gltf::readModel(bytesOf(gltfOf(bin, accessors, primitives, nodes)), "", model, error));
    CTEST_ASSERT((model.meshes.size() == 2U) && (model.instances.size() == 4U));
    const auto& strip = model.meshes[0];
    CTEST_ASSERT((strip.primitive == ez::mesh::Primitive::TriangleStrip) && (strip.indices == std::vector<uint32_t>({0U, 1U, 2U, 3U})));
    CTEST_ASSERT((strip.getVertexCount() == 4U) && near(strip.vertices[9], 1.0f) && near(strip.vertices[2], 0.0f));  // never moved
    CTEST_ASSERT(strip.normalsMade && (strip.getTriangleCount() == 2U));
    CTEST_ASSERT(near(strip.vertices[5], 1.0f) && near(strip.vertices[14], 1.0f));  // both triangles of the strip face +z
    const auto& line = model.meshes[1];
    CTEST_ASSERT((line.primitive == ez::mesh::Primitive::LineStrip) && line.indices.empty() && (!line.normalsMade));
    // the two nodes : the same meshes, each at its place
    CTEST_ASSERT((model.instances[0].mesh == 0U) && (model.instances[1].mesh == 1U) && (model.instances[2].mesh == 0U));
    CTEST_ASSERT((model.instances[0].name == "left") && (model.instances[2].name == "right"));
    CTEST_ASSERT(near(static_cast<float>(model.instances[0].matrix[12]), -2.0f) && near(static_cast<float>(model.instances[0].matrix[14]), 5.0f));
    CTEST_ASSERT(near(static_cast<float>(model.instances[2].matrix[12]), 2.0f));
    CTEST_ASSERT(model.getTriangleCount() == 4U);
    // unfolded : each instance placed
    ez::mesh::Mesh mesh;
    ez::mesh::Models::unfold(model, mesh);
    CTEST_ASSERT((mesh.getTriangleCount() == 4U) && near(at(mesh, 0U, 0U), -2.0f) && near(at(mesh, 0U, 2U), 5.0f));
    return true;
}

// its TEXCOORD_0 as the file gives it, floats or normalized shorts ; none without it ; one that is no VEC2 of its
// vertices said
bool TestEzMeshGltf_ModelKeepsItsUvs() {
    Bin bin;
    const auto positions = bin.addFloats(kTriangle);
    const auto uvs = bin.addFloats({0.0f, 0.0f, 1.0f, 0.0f, 0.25f, 0.75f});
    const auto shorts = bin.addShorts({0U, 0U, 65535U, 0U, 0U, 65535U});
    const auto accessors = accessor(positions, 3U, 5126, "VEC3") + "," + accessor(uvs, 3U, 5126, "VEC2") + "," + accessor(shorts, 3U, 5123, "VEC2", true) + "," +
        accessor(uvs, 2U, 5126, "VEC2");
    ez::mesh::Model model;
    ez::mesh::Error error;
    CTEST_ASSERT(ez::mesh::Gltf::readModel(bytesOf(gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":1}}")), "", model, error));
    const auto& mesh = model.meshes[0];
    CTEST_ASSERT((mesh.uvs.size() == 6U) && near(mesh.uvs[2], 1.0f) && near(mesh.uvs[4], 0.25f) && near(mesh.uvs[5], 0.75f));
    CTEST_ASSERT(ez::mesh::Gltf::readModel(bytesOf(gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":2}}")), "", model, error));
    CTEST_ASSERT(near(model.meshes[0].uvs[2], 1.0f) && near(model.meshes[0].uvs[5], 1.0f));
    CTEST_ASSERT(ez::mesh::Gltf::readModel(bytesOf(gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0}}")), "", model, error));
    CTEST_ASSERT(model.meshes[0].uvs.empty());
    CTEST_ASSERT(!ez::mesh::Gltf::readModel(bytesOf(gltfOf(bin, accessors, "{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":3}}")), "", model, error));
    CTEST_ASSERT(error.message.find("TEXCOORD_0") != std::string::npos);
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzMeshGltf(const std::string& vTest) {
    IfTestExist(TestEzMeshGltf_Triangle);
    else IfTestExist(TestEzMeshGltf_IndexedNormalsColors);
    else IfTestExist(TestEzMeshGltf_NodeTransforms);
    else IfTestExist(TestEzMeshGltf_MirrorKeepsTheOutside);
    else IfTestExist(TestEzMeshGltf_StripAndFan);
    else IfTestExist(TestEzMeshGltf_MaterialColor);
    else IfTestExist(TestEzMeshGltf_FirstMeshOfTheScene);
    else IfTestExist(TestEzMeshGltf_Glb);
    else IfTestExist(TestEzMeshGltf_BufferBeside);
    else IfTestExist(TestEzMeshGltf_Errors);
    else IfTestExist(TestEzMeshGltf_ModelKeepsItsMeshesAndTheirPlaces);
    else IfTestExist(TestEzMeshGltf_ModelKeepsItsUvs);
    return false;
}
