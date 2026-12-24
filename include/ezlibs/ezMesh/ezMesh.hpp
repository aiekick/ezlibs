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

// The meshes of the files : a mesh as nabla draws it (mesh.hpp : triangles
// without indices, 9 floats a vertex), its normals made again (normals.hpp),
// read from obj (obj.hpp), ply (ply.hpp), gltf and glb (gltf.hpp). readFile
// chooses the reader by the extension of the file.

#include "gltf.hpp"
#include "mesh.hpp"
#include "normals.hpp"
#include "obj.hpp"
#include "ply.hpp"

#include <string>

namespace ez {
namespace mesh {

// the mesh of a file, read by the reader of its extension (obj, ply, gltf, glb) ; another extension is an error that
// says it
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
