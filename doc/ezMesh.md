# ezMesh

The meshes of files, in the headers of `include/ezlibs/ezMesh/`, namespace `ez::mesh`, C++11, no exception.

| Header | What it holds |
|-|-|
|`ezMesh.hpp`|All of them, and `readFile` : the reader chosen by the extension of the file|
|`mesh.hpp`|`Mesh` (triangles without indices, 9 floats a vertex : position, normal, color rgb 0 to 1), `Error` (its message, its line in a text, its byte in a binary), `Builder` (the triangles collected corner by corner), `Numbers` (read with a dot whatever the locale)|
|`normals.hpp`|`Normals` : the normals made again, flat or smooth|
|`obj.hpp`|`Obj` : the Wavefront obj reader|
|`ply.hpp`|`Ply` : the ply reader, ascii and binary (little and big endian)|
|`gltf.hpp`|`Gltf` : the glTF 2.0 reader, `.gltf` and `.glb`|

## The mesh

Three vertices a triangle, no indices : the format the meshers of nabla make and draw. A color absent from the file
is black. A normal absent from some corner : all the normals of the mesh are made, smooth (`Mesh::normalsMade` says
so).

## The normals

- flat : each vertex takes the normal of its triangle ;
- smooth (by default) : the vertices at the same place, within `weld` (a part of the diagonal of the box of the mesh,
  0.00001 by default), are one ; each takes the normals of the triangles around it, weighed by their areas ; a
  triangle turned more than `angle` degrees from its own is left out, its edge stays sharp (180 by default : none).

A triangle is turned to the side its vertices' normals were ; the order of its vertices matters only where they had
none. A triangle of no area keeps the normals it had.

## obj

`v` (its color when the line gives it : `v x y z r g b`), `vn`, `f` : a polygon as a fan from its first corner,
`v`, `v/vt`, `v//vn`, `v/vt/vn`, negative indices counted back from the last one read. The rest (`vt`, `o`, `g`,
`s`, `usemtl`, `mtllib`, `l`, `p`...) is read past.

## ply

ascii, `binary_little_endian`, `binary_big_endian`. The element `vertex` gives `x y z`, `nx ny nz`, `red green blue`
(bytes and shorts made 0 to 1, floats as they are) ; the element `face` its list `vertex_indices` (or `vertex_index`),
a polygon as a fan. Every other element and property is read past.

## glTF

A `.gltf` (its buffers in files beside it, their uris `%XX` decoded, or in `data:` uris of base64) or a `.glb` (its
json chunk, its binary chunk for the buffer without uri). The mesh read is the first one of the scene : the first
node that carries one, depth first in the order of the scene, its transformation composed with those of its parents
(a `matrix`, or `translation` `rotation` `scale`) ; a file without scene gives its first mesh as it is. Each primitive
of the mesh in triangles (`TRIANGLES`, and `TRIANGLE_STRIP` and `TRIANGLE_FAN` unfolded ; points and lines are no
triangles), indexed or not :

- `POSITION`, moved and turned by the matrix ;
- `NORMAL`, turned by the normal matrix (the inverse transpose) ;
- `COLOR_0` (floats, or normalized bytes and shorts) ; without it the `baseColorFactor` of the material (white when
  the material says none), black without material.

A transformation that mirrors (a negative scale) turns the order of the triangles back : the outside stays out. Not
read, and said : an extension the file requires (`extensionsRequired` : draco, meshopt...), a sparse accessor. The
other meshes of the file (the multi mesh) are not read yet.

## Errors

Nothing is read in part : a number that is none, an index out of the file, a face of less than three corners, a
header that is none, data cut short. The error says the line of a text, the byte of a binary.

```cpp
#include <ezlibs/ezMesh/ezMesh.hpp>

ez::mesh::Mesh mesh;
ez::mesh::Error error;
if (!ez::mesh::readFile("suzanne.obj", mesh, error)) {
    printf("%s (line %zu, byte %zu)\n", error.message.c_str(), error.line, error.offset);
}
printf("%zu triangles\n", mesh.getTriangleCount());
```
