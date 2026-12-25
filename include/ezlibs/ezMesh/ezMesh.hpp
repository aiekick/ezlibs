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

// The meshes of the files : a model as its file gives it (model.hpp : its
// meshes with their indices and their way of drawing, its instances each with
// its model matrix), a mesh of triangles unfolded (mesh.hpp : 9 floats a
// vertex, the meshers' format), normals made (normals.hpp) ; read from obj
// (obj.hpp), ply (ply.hpp), gltf and glb (gltf.hpp). readModel and readFile
// choose the reader by the extension of the file.

#include "gltf.hpp"
#include "mesh.hpp"
#include "model.hpp"
#include "normals.hpp"
#include "obj.hpp"
#include "ply.hpp"

#include <string>

namespace ez {
namespace mesh {

// the model of a file, as it is, read by the reader of its extension (obj, ply, gltf, glb) ; another extension is an
// error that says it
inline bool readModel(const std::string& aFilePath, Model& aoModel, Error& aoError) {
    const auto extension = extensionOf(aFilePath);
    if (extension == "obj") {
        return Obj::readModelFile(aFilePath, aoModel, aoError);
    }
    if (extension == "ply") {
        return Ply::readModelFile(aFilePath, aoModel, aoError);
    }
    if ((extension == "gltf") || (extension == "glb")) {
        return Gltf::readModelFile(aFilePath, aoModel, aoError);
    }
    aoError = Error();
    aoError.message = "the meshes of a ." + extension + " file are not read : " + aFilePath;
    return false;
}

// the triangles of the model of a file in one mesh, each instance placed (Models::unfold), read by the reader of its
// extension (obj, ply, gltf, glb) ; another extension is an error that says it
inline bool readFile(const std::string& aFilePath, Mesh& aoMesh, Error& aoError) {
    const auto extension = extensionOf(aFilePath);
    if (extension == "obj") {
        return Obj::readFile(aFilePath, aoMesh, aoError);
    }
    if (extension == "ply") {
        return Ply::readFile(aFilePath, aoMesh, aoError);
    }
    if ((extension == "gltf") || (extension == "glb")) {
        return Gltf::readFile(aFilePath, aoMesh, aoError);
    }
    aoError = Error();
    aoError.message = "the meshes of a ." + extension + " file are not read : " + aFilePath;
    return false;
}

}  // namespace mesh
}  // namespace ez
