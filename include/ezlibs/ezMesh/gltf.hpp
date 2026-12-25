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

// The glTF 2.0 reader, as a model : a .gltf (its buffers in files beside it, or
// in data uris of base64) or a .glb (its json chunk, its binary chunk). A mesh
// of the model for each primitive of the file, as it is : its mode (points,
// lines, strips, loops, triangles, fans), its POSITION, its NORMAL, its COLOR_0
// (floats, or bytes and shorts made 0 to 1 ; without it the baseColorFactor of
// its material, white when the material says none, black without material), its
// TEXCOORD_0 (as the file gives it, its v going down the picture ; no uvs
// without it), its indices. An instance for each node of the scene that carries a mesh, depth
// first in the order of the scene, its model matrix its transformation composed
// with those of its parents (a matrix, or translation rotation scale), never put
// into the vertices ; a file without scene : each mesh as it is. What is not read
// is an error that says it : an extension the file requires (draco, meshopt...),
// a sparse accessor, data out of their buffer.

#include "model.hpp"
#include "../ezBase64.hpp"
#include "../ezJson.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ez {
namespace mesh {

class Gltf {
public:
    // a .gltf text or the bytes of a .glb, as a model ; aBaseDir the folder its relative uris are read from
    static bool readModel(const std::vector<uint8_t>& aBytes, const std::string& aBaseDir, Model& aoModel, Error& aoError) {
        aoModel = Model();
        Document doc;
        doc.baseDir = aBaseDir;
        std::string jsonText;
        if (isGlb(aBytes)) {
            if (!readGlb(aBytes, jsonText, doc.glbBinary, doc.hasGlbBinary, aoError)) {
                return false;
            }
        } else {
            jsonText.assign(aBytes.begin(), aBytes.end());
        }
        json::Error jsonError;
        if (!json::Value::parse(jsonText, doc.root, jsonError)) {
            return fail(aoError, "the json of the file is wrong : " + jsonError.message, jsonError.offset);
        }
        if (!checkExtensions(doc.root, aoError)) {
            return false;
        }
        if (doc.root.get("meshes").size() == 0U) {
            return fail(aoError, "the file has no mesh", 0U);
        }
        const auto& scenes = doc.root.get("scenes");
        const int64_t sceneIndex = doc.root.getInteger("scene", 0);
        if ((sceneIndex >= 0) && (static_cast<size_t>(sceneIndex) < scenes.size())) {
            const auto& sceneNodes = scenes.at(static_cast<size_t>(sceneIndex)).get("nodes");
            const auto root = identityMatrix();
            for (size_t nodeIdx = 0U; nodeIdx < sceneNodes.size(); ++nodeIdx) {
                if (!addNode(doc, sceneNodes.at(nodeIdx).asInteger(), root, 0U, aoModel, aoError)) {
                    return false;
                }
            }
        } else {
            // no scene : each mesh as it is
            for (size_t meshIdx = 0U; meshIdx < doc.root.get("meshes").size(); ++meshIdx) {
                if (!addInstances(doc, static_cast<int64_t>(meshIdx), identityMatrix(), std::string(), aoModel, aoError)) {
                    return false;
                }
            }
        }
        return true;
    }

    static bool readModelFile(const std::string& aFilePath, Model& aoModel, Error& aoError) {
        std::vector<uint8_t> bytes;
        if (!readBytes(aFilePath, bytes)) {
            return fail(aoError, "the file cannot be read : " + aFilePath, 0U);
        }
        return readModel(bytes, folderOf(aFilePath), aoModel, aoError);
    }

    // the triangles of the model in one mesh, each instance placed (Models::unfold) ; a model of no triangle is an error
    static bool read(const std::vector<uint8_t>& aBytes, const std::string& aBaseDir, Mesh& aoMesh, Error& aoError) {
        Model model;
        if (!readModel(aBytes, aBaseDir, model, aoError)) {
            return false;
        }
        Models::unfold(model, aoMesh);
        if (aoMesh.vertices.empty()) {
            return fail(aoError, "the file has no triangle", 0U);
        }
        return true;
    }

    static bool readFile(const std::string& aFilePath, Mesh& aoMesh, Error& aoError) {
        std::vector<uint8_t> bytes;
        if (!readBytes(aFilePath, bytes)) {
            return fail(aoError, "the file cannot be read : " + aFilePath, 0U);
        }
        return read(bytes, folderOf(aFilePath), aoMesh, aoError);
    }

private:
    // the mode of a primitive by default (triangles), and the last mode there is (triangle fan)
    static const int64_t kModeTriangles = 4;
    static const int64_t kModeTriangleFan = 6;

    struct Document {
        std::map<std::pair<int64_t, size_t>, size_t> meshOf;  // the mesh of the model each primitive of the file was read into
        std::string baseDir;
        std::vector<std::vector<uint8_t>> buffers;
        std::vector<bool> buffersRead;
        std::vector<uint8_t> glbBinary;
        bool hasGlbBinary{false};
        json::Value root;
    };

    static bool fail(Error& aoError, const std::string& aMessage, size_t aOffset) {
        aoError = Error();
        aoError.message = aMessage;
        aoError.offset = aOffset;
        return false;
    }

    static bool readBytes(const std::string& aFilePath, std::vector<uint8_t>& aoBytes) {
        std::ifstream file(aFilePath, std::ios::in | std::ios::binary);
        if (!file.is_open()) {
            return false;
        }
        aoBytes.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        return true;
    }

    static uint32_t readU32(const std::vector<uint8_t>& aBytes, size_t aOffset) {
        return static_cast<uint32_t>(aBytes[aOffset]) | (static_cast<uint32_t>(aBytes[aOffset + 1U]) << 8U) |
            (static_cast<uint32_t>(aBytes[aOffset + 2U]) << 16U) | (static_cast<uint32_t>(aBytes[aOffset + 3U]) << 24U);
    }

    static bool isGlb(const std::vector<uint8_t>& aBytes) {
        return (aBytes.size() >= 4U) && (aBytes[0] == 'g') && (aBytes[1] == 'l') && (aBytes[2] == 'T') && (aBytes[3] == 'F');
    }

    // the chunks of a glb : its json, its binary when it has one
    static bool readGlb(const std::vector<uint8_t>& aBytes, std::string& aoJson, std::vector<uint8_t>& aoBinary, bool& aoHasBinary, Error& aoError) {
        if (aBytes.size() < 20U) {
            return fail(aoError, "the glb is cut short", aBytes.size());
        }
        if (readU32(aBytes, 4U) != 2U) {
            return fail(aoError, "the glb is not of version 2", 4U);
        }
        const size_t length = readU32(aBytes, 8U);
        if (length > aBytes.size()) {
            return fail(aoError, "the glb is cut short", aBytes.size());
        }
        size_t offset = 12U;
        bool hasJson = false;
        while ((offset + 8U) <= length) {
            const size_t chunkLength = readU32(aBytes, offset);
            const uint32_t chunkType = readU32(aBytes, offset + 4U);
            const size_t start = offset + 8U;
            if ((start + chunkLength) > length) {
                return fail(aoError, "a chunk of the glb goes past its end", offset);
            }
            if ((chunkType == 0x4E4F534AU) && !hasJson) {
                aoJson.assign(aBytes.begin() + static_cast<std::ptrdiff_t>(start), aBytes.begin() + static_cast<std::ptrdiff_t>(start + chunkLength));
                hasJson = true;
            } else if ((chunkType == 0x004E4942U) && !aoHasBinary) {
                aoBinary.assign(aBytes.begin() + static_cast<std::ptrdiff_t>(start), aBytes.begin() + static_cast<std::ptrdiff_t>(start + chunkLength));
                aoHasBinary = true;
            }
            offset = start + chunkLength;
        }
        if (!hasJson) {
            return fail(aoError, "the glb has no json chunk", 12U);
        }
        return true;
    }

    // the extensions the file requires : none is read
    static bool checkExtensions(const json::Value& aRoot, Error& aoError) {
        const auto& required = aRoot.get("extensionsRequired");
        if (required.size() > 0U) {
            return fail(aoError, "the file requires the extension " + required.at(0U).asString() + ", which is not read", 0U);
        }
        return true;
    }

    // MATRICES : 16 doubles, by columns, as glTF writes them
    static void identity(double* apoMatrix) {
        for (size_t idx = 0U; idx < 16U; ++idx) {
            apoMatrix[idx] = ((idx % 5U) == 0U) ? 1.0 : 0.0;
        }
    }
    static void multiply(const double* apA, const double* apB, double* apoResult) {
        double result[16];
        for (size_t col = 0U; col < 4U; ++col) {
            for (size_t row = 0U; row < 4U; ++row) {
                double sum = 0.0;
                for (size_t idx = 0U; idx < 4U; ++idx) {
                    sum += apA[(idx * 4U) + row] * apB[(col * 4U) + idx];
                }
                result[(col * 4U) + row] = sum;
            }
        }
        std::memcpy(apoResult, result, sizeof(result));
    }
    // the numbers of a member that is an array, aCount of them, else the defaults left
    static void numbersOf(const json::Value& aNode, const char* apKey, size_t aCount, double* apoValues) {
        const auto& array = aNode.get(apKey);
        if (array.size() != aCount) {
            return;
        }
        for (size_t idx = 0U; idx < aCount; ++idx) {
            apoValues[idx] = array.at(idx).asNumber();
        }
    }
    // the local matrix of a node : its matrix, else its translation, rotation (a quaternion x y z w) and scale
    static void localMatrix(const json::Value& aNode, double* apoMatrix) {
        identity(apoMatrix);
        if (aNode.get("matrix").size() == 16U) {
            numbersOf(aNode, "matrix", 16U, apoMatrix);
            return;
        }
        double translation[3] = {0.0, 0.0, 0.0};
        double rotation[4] = {0.0, 0.0, 0.0, 1.0};
        double scale[3] = {1.0, 1.0, 1.0};
        numbersOf(aNode, "translation", 3U, translation);
        numbersOf(aNode, "rotation", 4U, rotation);
        numbersOf(aNode, "scale", 3U, scale);
        const double x = rotation[0];
        const double y = rotation[1];
        const double z = rotation[2];
        const double w = rotation[3];
        const double turn[9] = {1.0 - (2.0 * ((y * y) + (z * z))), 2.0 * ((x * y) + (z * w)), 2.0 * ((x * z) - (y * w)),  //
            2.0 * ((x * y) - (z * w)), 1.0 - (2.0 * ((x * x) + (z * z))), 2.0 * ((y * z) + (x * w)),                          //
            2.0 * ((x * z) + (y * w)), 2.0 * ((y * z) - (x * w)), 1.0 - (2.0 * ((x * x) + (y * y)))};
        for (size_t col = 0U; col < 3U; ++col) {
            for (size_t row = 0U; row < 3U; ++row) {
                apoMatrix[(col * 4U) + row] = turn[(col * 3U) + row] * scale[col];
            }
        }
        apoMatrix[12] = translation[0];
        apoMatrix[13] = translation[1];
        apoMatrix[14] = translation[2];
    }

    static std::string folderOf(const std::string& aFilePath) {
        const auto slash = aFilePath.find_last_of("/\\");
        return (slash == std::string::npos) ? std::string() : aFilePath.substr(0U, slash + 1U);
    }

    // a node and its children, depth first, each placed by its matrix composed with aParent : the instances of the
    // mesh it carries ; aDepth keeps a file whose nodes loop from looping
    static bool addNode(Document& aoDoc, int64_t aNode, const Matrix& aParent, size_t aDepth, Model& aoModel, Error& aoError) {
        const auto& nodes = aoDoc.root.get("nodes");
        if ((aNode < 0) || (static_cast<size_t>(aNode) >= nodes.size()) || (aDepth > 64U)) {
            return true;
        }
        const auto& node = nodes.at(static_cast<size_t>(aNode));
        double local[16];
        Matrix world;
        localMatrix(node, local);
        multiply(aParent.data(), local, world.data());
        const auto* pMesh = node.find("mesh");
        if ((pMesh != nullptr) && pMesh->isNumber() && (pMesh->asInteger() >= 0) && (static_cast<size_t>(pMesh->asInteger()) < aoDoc.root.get("meshes").size())) {
            if (!addInstances(aoDoc, pMesh->asInteger(), world, node.getString("name", ""), aoModel, aoError)) {
                return false;
            }
        }
        const auto& children = node.get("children");
        for (size_t childIdx = 0U; childIdx < children.size(); ++childIdx) {
            if (!addNode(aoDoc, children.at(childIdx).asInteger(), world, aDepth + 1U, aoModel, aoError)) {
                return false;
            }
        }
        return true;
    }

    // an instance of each primitive of a mesh of the file at a place ; a primitive is read once, whatever the nodes
    // that carry its mesh
    static bool addInstances(Document& aoDoc, int64_t aMesh, const Matrix& aMatrix, const std::string& aName, Model& aoModel, Error& aoError) {
        const auto& mesh = aoDoc.root.get("meshes").at(static_cast<size_t>(aMesh));
        const auto& primitives = mesh.get("primitives");
        for (size_t primIdx = 0U; primIdx < primitives.size(); ++primIdx) {
            const auto key = std::make_pair(aMesh, primIdx);
            auto found = aoDoc.meshOf.find(key);
            if (found == aoDoc.meshOf.end()) {
                ModelMesh read;
                read.name = mesh.getString("name", "");
                if (!readPrimitive(aoDoc, primitives.at(primIdx), read, aoError)) {
                    return false;
                }
                found = aoDoc.meshOf.insert(std::make_pair(key, aoModel.meshes.size())).first;
                aoModel.meshes.push_back(read);
            }
            Instance instance;
            instance.mesh = found->second;
            instance.matrix = aMatrix;
            instance.name = aName;
            aoModel.instances.push_back(instance);
        }
        return true;
    }

    // the bytes of a buffer : the binary chunk of a glb, a data uri of base64, a file beside the gltf ; read once
    static bool bufferOf(Document& aoDoc, int64_t aIndex, const std::vector<uint8_t>*& aopBuffer, Error& aoError) {
        const auto& buffers = aoDoc.root.get("buffers");
        if ((aIndex < 0) || (static_cast<size_t>(aIndex) >= buffers.size())) {
            return fail(aoError, "a buffer view names the buffer " + std::to_string(aIndex) + ", the file has " + std::to_string(buffers.size()), 0U);
        }
        const auto index = static_cast<size_t>(aIndex);
        if (aoDoc.buffers.size() < buffers.size()) {
            aoDoc.buffers.resize(buffers.size());
            aoDoc.buffersRead.resize(buffers.size(), false);
        }
        if (!aoDoc.buffersRead[index]) {
            const auto& buffer = buffers.at(index);
            const auto uri = buffer.getString("uri", "");
            auto& bytes = aoDoc.buffers[index];
            if (uri.empty()) {
                if ((index != 0U) || !aoDoc.hasGlbBinary) {
                    return fail(aoError, "the buffer " + std::to_string(aIndex) + " has no uri and the file no binary chunk", 0U);
                }
                bytes = aoDoc.glbBinary;
            } else if (uri.compare(0U, 5U, "data:") == 0) {
                const auto comma = uri.find(',');
                const auto marker = uri.find(";base64");
                if ((comma == std::string::npos) || (marker == std::string::npos) || (marker > comma) ||
                    !base64::decode(uri.substr(comma + 1U), bytes)) {
                    return fail(aoError, "the data uri of the buffer " + std::to_string(aIndex) + " is no base64", 0U);
                }
            } else {
                const auto path = aoDoc.baseDir + decodeUri(uri);
                if (!readBytes(path, bytes)) {
                    return fail(aoError, "the buffer " + std::to_string(aIndex) + " cannot be read : " + path, 0U);
                }
            }
            const auto byteLength = static_cast<size_t>(buffer.getInteger("byteLength", 0));
            if (bytes.size() < byteLength) {
                return fail(aoError, "the buffer " + std::to_string(aIndex) + " is shorter than its byteLength", 0U);
            }
            aoDoc.buffersRead[index] = true;
        }
        aopBuffer = &aoDoc.buffers[index];
        return true;
    }

    // a relative uri as a path : its %XX escapes decoded
    static std::string decodeUri(const std::string& aUri) {
        std::string res;
        for (size_t idx = 0U; idx < aUri.size(); ++idx) {
            if ((aUri[idx] == '%') && ((idx + 2U) < aUri.size())) {
                const auto high = hexOf(aUri[idx + 1U]);
                const auto low = hexOf(aUri[idx + 2U]);
                if ((high >= 0) && (low >= 0)) {
                    res += static_cast<char>((high * 16) + low);
                    idx += 2U;
                    continue;
                }
            }
            res += aUri[idx];
        }
        return res;
    }
    static int32_t hexOf(char aChr) {
        if ((aChr >= '0') && (aChr <= '9')) {
            return aChr - '0';
        }
        if ((aChr >= 'a') && (aChr <= 'f')) {
            return (aChr - 'a') + 10;
        }
        if ((aChr >= 'A') && (aChr <= 'F')) {
            return (aChr - 'A') + 10;
        }
        return -1;
    }

    static size_t componentCountOf(const std::string& aType) {
        if (aType == "SCALAR") {
            return 1U;
        }
        if (aType == "VEC2") {
            return 2U;
        }
        if (aType == "VEC3") {
            return 3U;
        }
        if (aType == "VEC4") {
            return 4U;
        }
        return 0U;
    }
    static size_t componentSizeOf(int64_t aComponentType) {
        switch (aComponentType) {
            case 5120:  // byte
            case 5121:  // unsigned byte
                return 1U;
            case 5122:  // short
            case 5123:  // unsigned short
                return 2U;
            case 5125:  // unsigned int
            case 5126:  // float
                return 4U;
            default:
                return 0U;
        }
    }
    // a component read, little endian as glTF writes it : made 0 to 1 (or -1 to 1) when it is normalized
    static double componentOf(const uint8_t* apData, int64_t aComponentType, bool aNormalized) {
        switch (aComponentType) {
            case 5120: {
                const auto value = static_cast<double>(static_cast<int8_t>(apData[0]));
                return aNormalized ? std::max(value / 127.0, -1.0) : value;
            }
            case 5121: {
                const auto value = static_cast<double>(apData[0]);
                return aNormalized ? (value / 255.0) : value;
            }
            case 5122: {
                const auto value = static_cast<double>(static_cast<int16_t>(static_cast<uint16_t>(apData[0] | (apData[1] << 8U))));
                return aNormalized ? std::max(value / 32767.0, -1.0) : value;
            }
            case 5123: {
                const auto value = static_cast<double>(static_cast<uint16_t>(apData[0] | (apData[1] << 8U)));
                return aNormalized ? (value / 65535.0) : value;
            }
            case 5125: {
                return static_cast<double>(static_cast<uint32_t>(apData[0]) | (static_cast<uint32_t>(apData[1]) << 8U) |
                    (static_cast<uint32_t>(apData[2]) << 16U) | (static_cast<uint32_t>(apData[3]) << 24U));
            }
            case 5126: {
                const uint32_t bits = static_cast<uint32_t>(apData[0]) | (static_cast<uint32_t>(apData[1]) << 8U) |
                    (static_cast<uint32_t>(apData[2]) << 16U) | (static_cast<uint32_t>(apData[3]) << 24U);
                float value = 0.0f;
                std::memcpy(&value, &bits, 4U);
                return static_cast<double>(value);
            }
            default:
                return 0.0;
        }
    }

    // the values of an accessor, aoComponents by item ; an accessor without buffer view is zeros
    static bool readAccessor(Document& aoDoc, int64_t aIndex, std::vector<double>& aoValues, size_t& aoComponents, Error& aoError) {
        const auto& accessors = aoDoc.root.get("accessors");
        if ((aIndex < 0) || (static_cast<size_t>(aIndex) >= accessors.size())) {
            return fail(aoError, "a primitive names the accessor " + std::to_string(aIndex) + ", the file has " + std::to_string(accessors.size()), 0U);
        }
        const auto& accessor = accessors.at(static_cast<size_t>(aIndex));
        const auto name = "the accessor " + std::to_string(aIndex);
        if (accessor.find("sparse") != nullptr) {
            return fail(aoError, name + " is sparse, which is not read", 0U);
        }
        const auto count = static_cast<size_t>(std::max<int64_t>(0, accessor.getInteger("count", 0)));
        const auto componentType = accessor.getInteger("componentType", 0);
        const auto components = componentCountOf(accessor.getString("type", ""));
        const auto componentSize = componentSizeOf(componentType);
        if ((components == 0U) || (componentSize == 0U)) {
            return fail(aoError, name + " has a type that is not read", 0U);
        }
        const bool normalized = accessor.getBool("normalized", false);
        aoComponents = components;
        aoValues.assign(count * components, 0.0);
        const auto* pView = accessor.find("bufferView");
        if (pView == nullptr) {
            return true;
        }
        const auto& views = aoDoc.root.get("bufferViews");
        const auto viewIndex = pView->asInteger();
        if ((viewIndex < 0) || (static_cast<size_t>(viewIndex) >= views.size())) {
            return fail(aoError, name + " names the buffer view " + std::to_string(viewIndex) + ", the file has " + std::to_string(views.size()), 0U);
        }
        const auto& view = views.at(static_cast<size_t>(viewIndex));
        const std::vector<uint8_t>* pBuffer = nullptr;
        if (!bufferOf(aoDoc, view.getInteger("buffer", -1), pBuffer, aoError)) {
            return false;
        }
        const auto elementSize = components * componentSize;
        const auto viewOffset = static_cast<size_t>(std::max<int64_t>(0, view.getInteger("byteOffset", 0)));
        const auto viewLength = static_cast<size_t>(std::max<int64_t>(0, view.getInteger("byteLength", 0)));
        const auto stride = static_cast<size_t>(std::max<int64_t>(0, view.getInteger("byteStride", 0)));
        const auto step = (stride > 0U) ? stride : elementSize;
        const auto start = static_cast<size_t>(std::max<int64_t>(0, accessor.getInteger("byteOffset", 0)));
        if (count > 0U) {
            const auto last = start + (step * (count - 1U)) + elementSize;
            if ((last > viewLength) || ((viewOffset + viewLength) > pBuffer->size())) {
                return fail(aoError, name + " goes past the end of its buffer view", 0U);
            }
        }
        const uint8_t* pBase = pBuffer->data() + viewOffset + start;
        for (size_t itemIdx = 0U; itemIdx < count; ++itemIdx) {
            for (size_t compIdx = 0U; compIdx < components; ++compIdx) {
                aoValues[(itemIdx * components) + compIdx] = componentOf(pBase + (itemIdx * step) + (compIdx * componentSize), componentType, normalized);
            }
        }
        return true;
    }

    // a primitive as it is : its way of drawing (its mode), its vertices (POSITION, NORMAL, COLOR_0 or the base color
    // of its material), its indices ; the normals of a primitive of triangles made when it has none
    static bool readPrimitive(Document& aoDoc, const json::Value& aPrimitive, ModelMesh& aoMesh, Error& aoError) {
        const auto mode = aPrimitive.getInteger("mode", kModeTriangles);
        if ((mode < 0) || (mode > kModeTriangleFan)) {
            return fail(aoError, "a primitive has the mode " + std::to_string(mode) + ", which is none", 0U);
        }
        aoMesh.primitive = static_cast<Primitive>(mode);
        const auto& attributes = aPrimitive.get("attributes");
        const auto* pPosition = attributes.find("POSITION");
        if (pPosition == nullptr) {
            return fail(aoError, "a primitive has no POSITION", 0U);
        }
        std::vector<double> positions;
        size_t components = 0U;
        if (!readAccessor(aoDoc, pPosition->asInteger(), positions, components, aoError)) {
            return false;
        }
        if (components != 3U) {
            return fail(aoError, "the POSITION of a primitive is no VEC3", 0U);
        }
        const size_t vertexCount = positions.size() / 3U;
        std::vector<double> normals;
        const auto* pNormal = attributes.find("NORMAL");
        if (pNormal != nullptr) {
            if (!readAccessor(aoDoc, pNormal->asInteger(), normals, components, aoError)) {
                return false;
            }
            if ((components != 3U) || (normals.size() != positions.size())) {
                return fail(aoError, "the NORMAL of a primitive is no VEC3 of its vertices", 0U);
            }
        }
        std::vector<double> colors;
        size_t colorComponents = 0U;
        const auto* pColor = attributes.find("COLOR_0");
        if (pColor != nullptr) {
            if (!readAccessor(aoDoc, pColor->asInteger(), colors, colorComponents, aoError)) {
                return false;
            }
            if (((colorComponents != 3U) && (colorComponents != 4U)) || ((colors.size() / colorComponents) != vertexCount)) {
                return fail(aoError, "the COLOR_0 of a primitive is no VEC3 nor VEC4 of its vertices", 0U);
            }
        }
        std::vector<double> uvs;
        const auto* pUv = attributes.find("TEXCOORD_0");
        if (pUv != nullptr) {
            if (!readAccessor(aoDoc, pUv->asInteger(), uvs, components, aoError)) {
                return false;
            }
            if ((components != kFloatsPerUv) || ((uvs.size() / kFloatsPerUv) != vertexCount)) {
                return fail(aoError, "the TEXCOORD_0 of a primitive is no VEC2 of its vertices", 0U);
            }
            aoMesh.uvs.reserve(uvs.size());
            for (const double value : uvs) {
                aoMesh.uvs.push_back(static_cast<float>(value));
            }
        }
        bool hasMaterialColor = false;
        double materialColor[4] = {1.0, 1.0, 1.0, 1.0};
        const auto* pMaterial = aPrimitive.find("material");
        if ((pColor == nullptr) && (pMaterial != nullptr)) {
            const auto& materials = aoDoc.root.get("materials");
            const auto materialIndex = pMaterial->asInteger();
            if ((materialIndex >= 0) && (static_cast<size_t>(materialIndex) < materials.size())) {
                numbersOf(materials.at(static_cast<size_t>(materialIndex)).get("pbrMetallicRoughness"), "baseColorFactor", 4U, materialColor);
                hasMaterialColor = true;
            }
        }
        aoMesh.vertices.resize(vertexCount * kFloatsPerVertex, 0.0f);
        for (size_t vertexIdx = 0U; vertexIdx < vertexCount; ++vertexIdx) {
            float* pVertex = &aoMesh.vertices[vertexIdx * kFloatsPerVertex];
            for (size_t axis = 0U; axis < 3U; ++axis) {
                pVertex[axis] = static_cast<float>(positions[(vertexIdx * 3U) + axis]);
                if (!normals.empty()) {
                    pVertex[3U + axis] = static_cast<float>(normals[(vertexIdx * 3U) + axis]);
                }
                if (!colors.empty()) {
                    pVertex[6U + axis] = static_cast<float>(colors[(vertexIdx * colorComponents) + axis]);
                } else if (hasMaterialColor) {
                    pVertex[6U + axis] = static_cast<float>(materialColor[axis]);
                }
            }
        }
        const auto* pIndices = aPrimitive.find("indices");
        if (pIndices != nullptr) {
            std::vector<double> indices;
            if (!readAccessor(aoDoc, pIndices->asInteger(), indices, components, aoError)) {
                return false;
            }
            if (components != 1U) {
                return fail(aoError, "the indices of a primitive are no SCALAR", 0U);
            }
            aoMesh.indices.reserve(indices.size());
            for (const double index : indices) {
                if ((index < 0.0) || (index >= static_cast<double>(vertexCount))) {
                    return fail(aoError, "a primitive names the vertex " + std::to_string(static_cast<int64_t>(index)) + ", it has " + std::to_string(vertexCount), 0U);
                }
                aoMesh.indices.push_back(static_cast<uint32_t>(index));
            }
        }
        Models::finish(aoMesh, normals.empty());
        return true;
    }
};

}  // namespace mesh
}  // namespace ez
