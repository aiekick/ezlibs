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

// A model as its file gives it, as little changed as can be : its meshes, each
// with the vertices of the file (9 floats a vertex : position, normal, color),
// its indices as the file gives them (none : its vertices in their order), the
// way its vertices are drawn (points, lines, triangles, strips, fans, loops :
// the modes of glTF) ; its instances, each a mesh and its model matrix (the
// place of the mesh in the scene, never put into its vertices). What changes is
// what has to : a polygon made triangles from its first corner, a normal absent
// from a mesh of triangles made, a color absent black. A model unfolded is a
// Mesh : its triangles, each instance placed by its matrix (what reads a single
// mesh of triangles, the meshers' format).

#include "mesh.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace ez {
namespace mesh {

// the way the vertices of a mesh are drawn : the modes of glTF, in their order
enum class Primitive : int32_t { Points = 0, Lines, LineLoop, LineStrip, Triangles, TriangleStrip, TriangleFan };

// a 4x4 matrix by columns, as glTF writes it
typedef std::array<double, 16> Matrix;

inline Matrix identityMatrix() {
    Matrix res{};
    res[0] = 1.0;
    res[5] = 1.0;
    res[10] = 1.0;
    res[15] = 1.0;
    return res;
}

// a mesh of a model, as its file gives it
struct ModelMesh {
    std::string name;
    Primitive primitive{Primitive::Triangles};
    std::vector<float> vertices;    // kFloatsPerVertex a vertex
    std::vector<float> uvs;         // kFloatsPerUv a vertex, as the file gives them ; empty when it gives none
    std::vector<uint32_t> indices;  // the vertices in their order when empty
    bool normalsMade{false};        // a mesh of triangles whose file gave no normal for some vertex : all of them made
    size_t getVertexCount() const {
        return vertices.size() / kFloatsPerVertex;
    }
    // the triangles it draws as it is, 0 for points and lines
    size_t getTriangleCount() const;
};

// a mesh of a model in its place
struct Instance {
    size_t mesh{0U};                   // its mesh, among those of the model
    Matrix matrix{identityMatrix()};   // its model matrix
    std::string name;
};

struct Model {
    std::vector<ModelMesh> meshes;
    std::vector<Instance> instances;
    // the triangles its instances draw
    size_t getTriangleCount() const {
        size_t res = 0U;
        for (const auto& instance : instances) {
            res += (instance.mesh < meshes.size()) ? meshes[instance.mesh].getTriangleCount() : 0U;
        }
        return res;
    }
    bool hasNormalsMade() const {
        for (const auto& mesh : meshes) {
            if (mesh.normalsMade) {
                return true;
            }
        }
        return false;
    }
};

class Models {
public:
    // the vertices of the triangles a mesh draws, three a triangle, as its way says : a strip turning every other one
    // back, a fan from its first vertex ; none for points and lines
    static std::vector<uint32_t> trianglesOf(const ModelMesh& aMesh) {
        std::vector<uint32_t> order;
        if (aMesh.indices.empty()) {
            order.resize(aMesh.getVertexCount());
            for (size_t vertexIdx = 0U; vertexIdx < order.size(); ++vertexIdx) {
                order[vertexIdx] = static_cast<uint32_t>(vertexIdx);
            }
        } else {
            order = aMesh.indices;
        }
        std::vector<uint32_t> res;
        if (aMesh.primitive == Primitive::Triangles) {
            res.assign(order.begin(), order.begin() + static_cast<std::ptrdiff_t>((order.size() / 3U) * 3U));
        } else if (aMesh.primitive == Primitive::TriangleStrip) {
            for (size_t cornerIdx = 2U; cornerIdx < order.size(); ++cornerIdx) {
                const bool even = ((cornerIdx % 2U) == 0U);
                res.push_back(order[even ? (cornerIdx - 2U) : (cornerIdx - 1U)]);
                res.push_back(order[even ? (cornerIdx - 1U) : (cornerIdx - 2U)]);
                res.push_back(order[cornerIdx]);
            }
        } else if (aMesh.primitive == Primitive::TriangleFan) {
            for (size_t cornerIdx = 2U; cornerIdx < order.size(); ++cornerIdx) {
                res.push_back(order[0]);
                res.push_back(order[cornerIdx - 1U]);
                res.push_back(order[cornerIdx]);
            }
        }
        return res;
    }

    static bool drawsTriangles(Primitive aPrimitive) {
        return (aPrimitive == Primitive::Triangles) || (aPrimitive == Primitive::TriangleStrip) || (aPrimitive == Primitive::TriangleFan);
    }

    // a mesh read : the normals of a mesh of triangles made when some vertex had none (aMissingNormal)
    static void finish(ModelMesh& aoMesh, bool aMissingNormal) {
        aoMesh.normalsMade = aMissingNormal && drawsTriangles(aoMesh.primitive);
        if (aoMesh.normalsMade) {
            Normals::makeShared(aoMesh.vertices, trianglesOf(aoMesh), Normals::Settings());
        }
    }

    // the triangles of a model, each instance placed by its matrix : positions moved, normals turned by the normal
    // matrix, the order of a triangle turned back when its matrix mirrors
    static void unfold(const Model& aModel, Mesh& aoMesh) {
        aoMesh = Mesh();
        for (const auto& instance : aModel.instances) {
            if (instance.mesh >= aModel.meshes.size()) {
                continue;
            }
            const auto& mesh = aModel.meshes[instance.mesh];
            const auto corners = trianglesOf(mesh);
            const double* pM = instance.matrix.data();
            const double cofactor[9] = {(pM[5] * pM[10]) - (pM[6] * pM[9]), (pM[6] * pM[8]) - (pM[4] * pM[10]), (pM[4] * pM[9]) - (pM[5] * pM[8]),
                (pM[2] * pM[9]) - (pM[1] * pM[10]), (pM[0] * pM[10]) - (pM[2] * pM[8]), (pM[1] * pM[8]) - (pM[0] * pM[9]),
                (pM[1] * pM[6]) - (pM[2] * pM[5]), (pM[2] * pM[4]) - (pM[0] * pM[6]), (pM[0] * pM[5]) - (pM[1] * pM[4])};
            const double determinant = (pM[0] * cofactor[0]) + (pM[1] * cofactor[1]) + (pM[2] * cofactor[2]);
            const double sign = (determinant < 0.0) ? -1.0 : 1.0;
            for (size_t triIdx = 0U; (triIdx + 2U) < corners.size(); triIdx += 3U) {
                const uint32_t order[3] = {corners[triIdx], (determinant < 0.0) ? corners[triIdx + 2U] : corners[triIdx + 1U],
                    (determinant < 0.0) ? corners[triIdx + 1U] : corners[triIdx + 2U]};
                for (const auto vertex : order) {
                    if (vertex >= mesh.getVertexCount()) {
                        continue;
                    }
                    const float* pV = &mesh.vertices[vertex * kFloatsPerVertex];
                    double turned[3];
                    for (size_t row = 0U; row < 3U; ++row) {
                        aoMesh.vertices.push_back(static_cast<float>((pM[row] * pV[0]) + (pM[4U + row] * pV[1]) + (pM[8U + row] * pV[2]) + pM[12U + row]));
                        turned[row] = (cofactor[row] * pV[3]) + (cofactor[3U + row] * pV[4]) + (cofactor[6U + row] * pV[5]);
                    }
                    const double length = std::sqrt((turned[0] * turned[0]) + (turned[1] * turned[1]) + (turned[2] * turned[2]));
                    for (size_t row = 0U; row < 3U; ++row) {
                        aoMesh.vertices.push_back((length > 0.0) ? static_cast<float>(sign * turned[row] / length) : 0.0f);
                    }
                    aoMesh.vertices.insert(aoMesh.vertices.end(), pV + 6, pV + 9);
                }
            }
            aoMesh.normalsMade = aoMesh.normalsMade || mesh.normalsMade;
        }
    }
};

inline size_t ModelMesh::getTriangleCount() const {
    return Models::trianglesOf(*this).size() / 3U;
}

}  // namespace mesh
}  // namespace ez
