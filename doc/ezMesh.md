# ezMesh

The meshes of files, in the headers of `include/ezlibs/ezMesh/`, namespace `ez::mesh`, C++11, no exception.

| Header | What it holds |
|-|-|
|`ezMesh.hpp`|All of them, and `readModel` / `readFile` : the reader chosen by the extension of the file|
|`model.hpp`|`Model` (its meshes and its instances), `ModelMesh` (the vertices of the file, its indices, its `Primitive`), `Instance` (a mesh and its model matrix), `Models` (the triangles of a mesh, a mesh finished, a model unfolded into a `Mesh`)|
|`mesh.hpp`|`Mesh` (triangles without indices, 9 floats a vertex : position, normal, color rgb 0 to 1), `Error` (its message, its line in a text, its byte in a binary), `Builder` (the triangles collected corner by corner), `Numbers` (read with a dot whatever the locale)|
|`normals.hpp`|`Normals` : the normals made again, flat or smooth|
|`obj.hpp`|`Obj` : the Wavefront obj reader|
|`ply.hpp`|`Ply` : the ply reader, ascii and binary (little and big endian)|
|`gltf.hpp`|`Gltf` : the glTF 2.0 reader, `.gltf` and `.glb`|

## The model

A model is read as its file gives it, as little changed as can be : `readModel`.

- **Its meshes** : the vertices of the file (9 floats : position, normal, color), their texture coordinates beside
  them (`uvs`, 2 floats a vertex, as the file gives them ; empty when it gives none), its indices as the file gives
  them (none : its vertices in their order), its way of drawing (`Primitive` : points, lines, line loop, line strip,
  triangles, triangle strip, triangle fan, the modes of glTF), its name.
- **Its instances** : a mesh and its model matrix (by columns), its place in the scene, never put into its vertices.
  A mesh carried by two nodes is read once, with two instances.
- **What changes** is what has to : a polygon made triangles from its first corner (the one change OpenGL core
  needs), a normal absent from a mesh of triangles made (smooth, `Normals::makeShared` : the vertices stay those of
  the file), a color absent black. Lines and points have no normal made.
- **Unfolded** (`Models::unfold`), a model is a `Mesh` : its triangles, each instance placed by its matrix (normals
  turned by the normal matrix, a mirror turning the triangles back) ; `readFile` and the `read` of each reader give
  that.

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

A mesh of each object (`o`) for each way it draws : its faces (`f`, a polygon made triangles from its first corner),
its lines (`l`, segments), its points (`p`) ; faces before any `o` are a first mesh. `v` (its color when the line
gives it : `v x y z r g b`), `vt` (`u v`), `vn`. A vertex is a position with its texture coordinate and its normal
(`v`, `v/vt`, `v//vn`, `v/vt/vn`), shared by the corners that name the same ; negative indices count back from the
last one read. A mesh none of whose corners names a `vt` has no uvs ; in the others, a corner that names none reads
`0 0`. The rest (`g`, `s`, `usemtl`, `mtllib`...) is read past. An obj places nothing : each instance has no move.

## ply

ascii, `binary_little_endian`, `binary_big_endian`. Its vertices as they are : the element `vertex` gives `x y z`,
`nx ny nz`, `red green blue` (bytes and shorts made 0 to 1, floats as they are), its texture coordinates (`u v`,
`s t`, `texture_u texture_v` or `texture_s texture_t` ; no uvs without a pair). A mesh of its faces (the list
`vertex_indices`, or `vertex_index`, a polygon made triangles), a mesh of its edges (`edge` : `vertex1 vertex2`), its
vertices as points when it has neither. Every other element and property is read past.

## glTF

A `.gltf` (its buffers in files beside it, their uris `%XX` decoded, or in `data:` uris of base64) or a `.glb` (its
json chunk, its binary chunk for the buffer without uri). A mesh of each primitive, as it is : its mode, its indices,
its `POSITION`, its `NORMAL`, its `COLOR_0` (floats, or normalized bytes and shorts ; without it the
`baseColorFactor` of the material, white when the material says none, black without material), its `TEXCOORD_0`
(floats, or normalized bytes and shorts ; as the file gives it, its `v` going down the picture). An instance for each
node of the scene that carries a mesh, depth first in the order of the scene, its model matrix its transformation
composed with those of its parents (a `matrix`, or `translation` `rotation` `scale`) ; a file without scene gives
each mesh as it is. Not read, and said : an extension the file requires (`extensionsRequired` : draco, meshopt...),
a sparse accessor.

## Errors

Nothing is read in part : a number that is none, an index out of the file, a face of less than three corners, a
header that is none, data cut short. The error says the line of a text, the byte of a binary.

```cpp
#include <ezlibs/ezMesh/ezMesh.hpp>

ez::mesh::Model model;
ez::mesh::Error error;
if (ez::mesh::readModel("scene.gltf", model, error)) {
    printf("%zu meshes, %zu instances, %zu triangles\n", model.meshes.size(), model.instances.size(), model.getTriangleCount());
}
ez::mesh::Mesh mesh;  // the triangles unfolded, each instance placed
if (!ez::mesh::readFile("suzanne.obj", mesh, error)) {
    printf("%s (line %zu, byte %zu)\n", error.message.c_str(), error.line, error.offset);
}
printf("%zu triangles\n", mesh.getTriangleCount());
```
