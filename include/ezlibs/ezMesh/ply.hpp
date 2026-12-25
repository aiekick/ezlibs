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

// The ply reader, as a model : ascii, binary little endian and big endian. Its
// vertices as they are : the element vertex gives x y z, nx ny nz, red green
// blue (bytes made 0 to 1, shorts too, floats taken as they are), its texture
// coordinates (u v, s t, texture_u texture_v or texture_s texture_t, as the
// file gives them ; no uvs without them) ; a mesh of
// its faces (the list vertex_indices, or vertex_index ; a polygon made
// triangles from its first corner), a mesh of its edges (vertex1 vertex2), its
// vertices as points when it has neither ; each with an instance of no move.
// Every other element and property is read past. A header that is none, data cut short, an index out
// of the vertices : an error that says its line (ascii) or its byte (binary).

#include "model.hpp"

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace ez {
namespace mesh {

class Ply {
public:
    static bool readModel(const std::vector<uint8_t>& aBytes, Model& aoModel, Error& aoError) {
        aoModel = Model();
        Header header;
        if (!readHeader(aBytes, header, aoError)) {
            return false;
        }
        Data data(aBytes, header.dataStart, header.format, header.headerLines);
        std::vector<float> vertices;
        std::vector<float> uvs;
        bool hasUvs = false;
        std::vector<uint32_t> faces;
        std::vector<uint32_t> edges;
        bool hasNormals = false;
        uint64_t vertexCount = 0U;
        std::vector<double> values;
        for (const auto& element : header.elements) {
            const bool isVertex = (element.name == "vertex");
            const bool isFace = (element.name == "face");
            const bool isEdge = (element.name == "edge");
            Slots slots;
            if (isVertex) {
                slots = slotsOf(element);
                if ((slots.position[0] < 0) || (slots.position[1] < 0) || (slots.position[2] < 0)) {
                    return fail(aoError, "the vertices have no x y z", header.headerLines, 0U);
                }
                hasNormals = (slots.normal[0] >= 0) && (slots.normal[1] >= 0) && (slots.normal[2] >= 0);
                hasUvs = (slots.uv[0] >= 0) && (slots.uv[1] >= 0);
                vertexCount = element.count;
            }
            const int32_t faceList = isFace ? faceListOf(element) : -1;
            const int32_t edgeFrom = isEdge ? propertyOf(element, "vertex1") : -1;
            const int32_t edgeTo = isEdge ? propertyOf(element, "vertex2") : -1;
            for (uint64_t itemIdx = 0U; itemIdx < element.count; ++itemIdx) {
                if (isVertex) {
                    vertices.resize(static_cast<size_t>(itemIdx + 1U) * kFloatsPerVertex, 0.0f);
                    if (hasUvs) {
                        uvs.resize(static_cast<size_t>(itemIdx + 1U) * kFloatsPerUv, 0.0f);
                    }
                }
                uint32_t edge[2] = {0U, 0U};
                for (size_t propIdx = 0U; propIdx < element.properties.size(); ++propIdx) {
                    const auto& property = element.properties[propIdx];
                    values.clear();
                    if (!data.readProperty(property, values)) {
                        return fail(aoError, "the data stop before the end of the element " + element.name, data.getLine(), data.getOffset());
                    }
                    if (isVertex && !values.empty()) {
                        storeVertexValue(slots, static_cast<int32_t>(propIdx), property.type, values[0], &vertices[static_cast<size_t>(itemIdx) * kFloatsPerVertex]);
                        for (size_t axis = 0U; hasUvs && (axis < kFloatsPerUv); ++axis) {
                            if (slots.uv[axis] == static_cast<int32_t>(propIdx)) {
                                uvs[(static_cast<size_t>(itemIdx) * kFloatsPerUv) + axis] = static_cast<float>(values[0]);
                            }
                        }
                    }
                    if (isFace && (static_cast<int32_t>(propIdx) == faceList)) {
                        if (values.size() < 3U) {
                            return fail(aoError, "a face has less than three corners", data.getLine(), data.getOffset());
                        }
                        for (const double index : values) {
                            if (!isVertexOf(index, vertexCount)) {
                                return fail(aoError, "a face names the vertex " + std::to_string(static_cast<int64_t>(index)) + ", the file has " +
                                        std::to_string(vertexCount),
                                    data.getLine(), data.getOffset());
                            }
                        }
                        // a polygon made triangles from its first corner
                        for (size_t cornerIdx = 2U; cornerIdx < values.size(); ++cornerIdx) {
                            faces.push_back(static_cast<uint32_t>(values[0]));
                            faces.push_back(static_cast<uint32_t>(values[cornerIdx - 1U]));
                            faces.push_back(static_cast<uint32_t>(values[cornerIdx]));
                        }
                    }
                    const auto prop = static_cast<int32_t>(propIdx);
                    if (isEdge && ((prop == edgeFrom) || (prop == edgeTo)) && !values.empty()) {
                        if (!isVertexOf(values[0], vertexCount)) {
                            return fail(aoError, "an edge names the vertex " + std::to_string(static_cast<int64_t>(values[0])) + ", the file has " +
                                    std::to_string(vertexCount),
                                data.getLine(), data.getOffset());
                        }
                        edge[(prop == edgeFrom) ? 0 : 1] = static_cast<uint32_t>(values[0]);
                    }
                }
                if (isEdge && (edgeFrom >= 0) && (edgeTo >= 0)) {
                    edges.push_back(edge[0]);
                    edges.push_back(edge[1]);
                }
                data.endItem();
            }
        }
        // its faces, its edges ; its vertices alone, points
        const auto addMesh = [&aoModel, &vertices, &uvs, hasNormals](Primitive aPrimitive, const std::vector<uint32_t>& aIndices) {
            ModelMesh mesh;
            mesh.primitive = aPrimitive;
            mesh.vertices = vertices;
            mesh.uvs = uvs;
            mesh.indices = aIndices;
            Models::finish(mesh, !hasNormals);
            Instance instance;
            instance.mesh = aoModel.meshes.size();
            aoModel.meshes.push_back(mesh);
            aoModel.instances.push_back(instance);
        };
        if (!faces.empty()) {
            addMesh(Primitive::Triangles, faces);
        }
        if (!edges.empty()) {
            addMesh(Primitive::Lines, edges);
        }
        if (faces.empty() && edges.empty() && !vertices.empty()) {
            addMesh(Primitive::Points, std::vector<uint32_t>());
        }
        return true;
    }

    static bool readModelFile(const std::string& aFilePath, Model& aoModel, Error& aoError) {
        std::vector<uint8_t> bytes;
        if (!readBytes(aFilePath, bytes, aoError)) {
            return false;
        }
        return readModel(bytes, aoModel, aoError);
    }

    // the triangles of the model in one mesh (Models::unfold)
    static bool read(const std::vector<uint8_t>& aBytes, Mesh& aoMesh, Error& aoError) {
        Model model;
        if (!readModel(aBytes, model, aoError)) {
            return false;
        }
        Models::unfold(model, aoMesh);
        return true;
    }

    static bool readFile(const std::string& aFilePath, Mesh& aoMesh, Error& aoError) {
        std::vector<uint8_t> bytes;
        if (!readBytes(aFilePath, bytes, aoError)) {
            return false;
        }
        return read(bytes, aoMesh, aoError);
    }

private:
    enum Format { Format_Ascii = 0, Format_BigEndian, Format_LittleEndian };
    enum Type { Type_None = 0, Type_Double, Type_Float, Type_Int16, Type_Int32, Type_Int8, Type_Uint16, Type_Uint32, Type_Uint8 };

    struct Property {
        Type countType{Type_None};
        bool isList{false};
        std::string name;
        Type type{Type_None};
    };
    struct Element {
        uint64_t count{0U};
        std::string name;
        std::vector<Property> properties;
    };
    struct Header {
        size_t dataStart{0U};
        std::vector<Element> elements;
        Format format{Format_Ascii};
        size_t headerLines{0U};
    };
    // where the vertex values go : the property of each, -1 when absent
    struct Slots {
        int32_t color[3]{-1, -1, -1};
        int32_t normal[3]{-1, -1, -1};
        int32_t position[3]{-1, -1, -1};
        int32_t uv[2]{-1, -1};
    };

    // the values of the data, read one after the other, ascii or binary
    class Data {
    public:
        Data(const std::vector<uint8_t>& aBytes, size_t aStart, Format aFormat, size_t aHeaderLines)
            : m_bytes(aBytes), m_format(aFormat), m_line(aHeaderLines + 1U), m_offset(aStart) {
        }
        // a property of an item : its value, or the items of its list
        bool readProperty(const Property& aProperty, std::vector<double>& aoValues) {
            if (!aProperty.isList) {
                double value = 0.0;
                if (!readValue(aProperty.type, value)) {
                    return false;
                }
                aoValues.push_back(value);
                return true;
            }
            double count = 0.0;
            if (!readValue(aProperty.countType, count) || (count < 0.0)) {
                return false;
            }
            for (uint64_t itemIdx = 0U; itemIdx < static_cast<uint64_t>(count); ++itemIdx) {
                double value = 0.0;
                if (!readValue(aProperty.type, value)) {
                    return false;
                }
                aoValues.push_back(value);
            }
            return true;
        }
        // an item read : an ascii item ends its line
        void endItem() {
            if (m_format != Format_Ascii) {
                return;
            }
            while ((m_offset < m_bytes.size()) && (m_bytes[m_offset] != '\n')) {
                ++m_offset;
            }
            if (m_offset < m_bytes.size()) {
                ++m_offset;
                ++m_line;
            }
        }
        size_t getLine() const {
            return (m_format == Format_Ascii) ? m_line : 0U;
        }
        size_t getOffset() const {
            return (m_format == Format_Ascii) ? 0U : m_offset;
        }

    private:
        static size_t sizeOf(Type aType) {
            switch (aType) {
                case Type_Int8:
                case Type_Uint8:
                    return 1U;
                case Type_Int16:
                case Type_Uint16:
                    return 2U;
                case Type_Int32:
                case Type_Uint32:
                case Type_Float:
                    return 4U;
                case Type_Double:
                    return 8U;
                default:
                    return 0U;
            }
        }
        bool readValue(Type aType, double& aoValue) {
            if (m_format == Format_Ascii) {
                while ((m_offset < m_bytes.size()) && ((m_bytes[m_offset] == ' ') || (m_bytes[m_offset] == '\t') || (m_bytes[m_offset] == '\r'))) {
                    ++m_offset;
                }
                if ((m_offset >= m_bytes.size()) || (m_bytes[m_offset] == '\n')) {
                    return false;  // the line ends before the item
                }
                const char* cursor = reinterpret_cast<const char*>(m_bytes.data()) + m_offset;
                const char* const end = reinterpret_cast<const char*>(m_bytes.data()) + m_bytes.size();
                const char* const start = cursor;
                if (!Numbers::readDouble(cursor, end, aoValue)) {
                    return false;
                }
                m_offset += static_cast<size_t>(cursor - start);
                return true;
            }
            const size_t size = sizeOf(aType);
            if ((size == 0U) || ((m_offset + size) > m_bytes.size())) {
                return false;
            }
            uint8_t raw[8]{};
            for (size_t byteIdx = 0U; byteIdx < size; ++byteIdx) {
                // the bytes put in the order of the machine : a little endian one assumed (x86, arm)
                const size_t from = (m_format == Format_LittleEndian) ? byteIdx : (size - 1U - byteIdx);
                raw[byteIdx] = m_bytes[m_offset + from];
            }
            m_offset += size;
            aoValue = decode(aType, raw);
            return true;
        }
        static double decode(Type aType, const uint8_t* apRaw) {
            switch (aType) {
                case Type_Int8:
                    return static_cast<double>(static_cast<int8_t>(apRaw[0]));
                case Type_Uint8:
                    return static_cast<double>(apRaw[0]);
                case Type_Int16: {
                    int16_t value = 0;
                    std::memcpy(&value, apRaw, 2U);
                    return static_cast<double>(value);
                }
                case Type_Uint16: {
                    uint16_t value = 0U;
                    std::memcpy(&value, apRaw, 2U);
                    return static_cast<double>(value);
                }
                case Type_Int32: {
                    int32_t value = 0;
                    std::memcpy(&value, apRaw, 4U);
                    return static_cast<double>(value);
                }
                case Type_Uint32: {
                    uint32_t value = 0U;
                    std::memcpy(&value, apRaw, 4U);
                    return static_cast<double>(value);
                }
                case Type_Float: {
                    float value = 0.0f;
                    std::memcpy(&value, apRaw, 4U);
                    return static_cast<double>(value);
                }
                case Type_Double: {
                    double value = 0.0;
                    std::memcpy(&value, apRaw, 8U);
                    return value;
                }
                default:
                    return 0.0;
            }
        }

        const std::vector<uint8_t>& m_bytes;
        Format m_format;
        size_t m_line;
        size_t m_offset;
    };

    static bool readBytes(const std::string& aFilePath, std::vector<uint8_t>& aoBytes, Error& aoError) {
        std::ifstream file(aFilePath, std::ios::in | std::ios::binary);
        if (!file.is_open()) {
            aoError = Error();
            aoError.message = "the file cannot be read : " + aFilePath;
            return false;
        }
        aoBytes.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        return true;
    }
    static bool isVertexOf(double aIndex, uint64_t aVertexCount) {
        return (aIndex >= 0.0) && (aIndex < static_cast<double>(aVertexCount));
    }
    // the place of a property that is no list among those of an element, -1 when it has none of that name
    static int32_t propertyOf(const Element& aElement, const char* apName) {
        for (size_t propIdx = 0U; propIdx < aElement.properties.size(); ++propIdx) {
            if ((!aElement.properties[propIdx].isList) && (aElement.properties[propIdx].name == apName)) {
                return static_cast<int32_t>(propIdx);
            }
        }
        return -1;
    }
    static bool fail(Error& aoError, const std::string& aMessage, size_t aLine, size_t aOffset) {
        aoError = Error();
        aoError.message = aMessage;
        aoError.line = aLine;
        aoError.offset = aOffset;
        return false;
    }

    static Type typeOf(const std::string& aName) {
        if ((aName == "char") || (aName == "int8")) {
            return Type_Int8;
        }
        if ((aName == "uchar") || (aName == "uint8")) {
            return Type_Uint8;
        }
        if ((aName == "short") || (aName == "int16")) {
            return Type_Int16;
        }
        if ((aName == "ushort") || (aName == "uint16")) {
            return Type_Uint16;
        }
        if ((aName == "int") || (aName == "int32")) {
            return Type_Int32;
        }
        if ((aName == "uint") || (aName == "uint32")) {
            return Type_Uint32;
        }
        if ((aName == "float") || (aName == "float32")) {
            return Type_Float;
        }
        if ((aName == "double") || (aName == "float64")) {
            return Type_Double;
        }
        return Type_None;
    }

    // the words of a line of the header
    static std::vector<std::string> wordsOf(const std::string& aLine) {
        std::vector<std::string> words;
        size_t pos = 0U;
        while (pos < aLine.size()) {
            while ((pos < aLine.size()) && ((aLine[pos] == ' ') || (aLine[pos] == '\t') || (aLine[pos] == '\r'))) {
                ++pos;
            }
            const size_t start = pos;
            while ((pos < aLine.size()) && (aLine[pos] != ' ') && (aLine[pos] != '\t') && (aLine[pos] != '\r')) {
                ++pos;
            }
            if (pos > start) {
                words.push_back(aLine.substr(start, pos - start));
            }
        }
        return words;
    }

    static bool readHeader(const std::vector<uint8_t>& aBytes, Header& aoHeader, Error& aoError) {
        size_t pos = 0U;
        size_t line = 0U;
        bool formatSaid = false;
        while (pos < aBytes.size()) {
            ++line;
            size_t end = pos;
            while ((end < aBytes.size()) && (aBytes[end] != '\n')) {
                ++end;
            }
            const std::string text(reinterpret_cast<const char*>(aBytes.data()) + pos, end - pos);
            pos = (end < aBytes.size()) ? (end + 1U) : end;
            const auto words = wordsOf(text);
            if (line == 1U) {
                if ((words.size() != 1U) || (words[0] != "ply")) {
                    return fail(aoError, "the file is no ply : it does not start with ply", line, 0U);
                }
                continue;
            }
            if (words.empty() || (words[0] == "comment") || (words[0] == "obj_info")) {
                continue;
            }
            if (words[0] == "end_header") {
                if (!formatSaid) {
                    return fail(aoError, "the header says no format", line, 0U);
                }
                aoHeader.dataStart = pos;
                aoHeader.headerLines = line;
                return true;
            }
            if (words[0] == "format") {
                if (words.size() < 2U) {
                    return fail(aoError, "the format is not said", line, 0U);
                }
                if (words[1] == "ascii") {
                    aoHeader.format = Format_Ascii;
                } else if (words[1] == "binary_little_endian") {
                    aoHeader.format = Format_LittleEndian;
                } else if (words[1] == "binary_big_endian") {
                    aoHeader.format = Format_BigEndian;
                } else {
                    return fail(aoError, "the format " + words[1] + " is not read", line, 0U);
                }
                formatSaid = true;
            } else if (words[0] == "element") {
                if (words.size() < 3U) {
                    return fail(aoError, "an element has no name or no count", line, 0U);
                }
                Element element;
                element.name = words[1];
                const char* cursor = words[2].data();
                int64_t count = 0;
                if (!Numbers::readInteger(cursor, cursor + words[2].size(), count) || (count < 0)) {
                    return fail(aoError, "an element has a count that is no number", line, 0U);
                }
                element.count = static_cast<uint64_t>(count);
                aoHeader.elements.push_back(element);
            } else if (words[0] == "property") {
                if (aoHeader.elements.empty()) {
                    return fail(aoError, "a property comes before any element", line, 0U);
                }
                Property property;
                if ((words.size() >= 5U) && (words[1] == "list")) {
                    property.isList = true;
                    property.countType = typeOf(words[2]);
                    property.type = typeOf(words[3]);
                    property.name = words[4];
                } else if (words.size() >= 3U) {
                    property.type = typeOf(words[1]);
                    property.name = words[2];
                }
                if ((property.type == Type_None) || (property.isList && (property.countType == Type_None))) {
                    return fail(aoError, "a property has a type that is not read", line, 0U);
                }
                aoHeader.elements.back().properties.push_back(property);
            }
        }
        return fail(aoError, "the header has no end_header", line, 0U);
    }

    static Slots slotsOf(const Element& aElement) {
        static const char* const sNames[9] = {"x", "y", "z", "nx", "ny", "nz", "red", "green", "blue"};
        Slots slots;
        for (size_t propIdx = 0U; propIdx < aElement.properties.size(); ++propIdx) {
            const auto& name = aElement.properties[propIdx].name;
            for (size_t nameIdx = 0U; nameIdx < 9U; ++nameIdx) {
                if ((name != sNames[nameIdx]) || aElement.properties[propIdx].isList) {
                    continue;
                }
                int32_t* pSlot = (nameIdx < 3U) ? &slots.position[nameIdx] : ((nameIdx < 6U) ? &slots.normal[nameIdx - 3U] : &slots.color[nameIdx - 6U]);
                *pSlot = static_cast<int32_t>(propIdx);
            }
        }
        // its texture coordinates, by the first pair of names it has
        static const char* const sUvNames[4][2] = {{"u", "v"}, {"s", "t"}, {"texture_u", "texture_v"}, {"texture_s", "texture_t"}};
        for (const auto& names : sUvNames) {
            const int32_t first = propertyOf(aElement, names[0]);
            const int32_t second = propertyOf(aElement, names[1]);
            if ((first >= 0) && (second >= 0)) {
                slots.uv[0] = first;
                slots.uv[1] = second;
                break;
            }
        }
        return slots;
    }

    static int32_t faceListOf(const Element& aElement) {
        for (size_t propIdx = 0U; propIdx < aElement.properties.size(); ++propIdx) {
            const auto& property = aElement.properties[propIdx];
            if (property.isList && ((property.name == "vertex_indices") || (property.name == "vertex_index"))) {
                return static_cast<int32_t>(propIdx);
            }
        }
        return -1;
    }

    // a color made 0 to 1 : a byte by 255, a short by 65535, a float as it is
    static float colorOf(Type aType, double aValue) {
        if ((aType == Type_Uint8) || (aType == Type_Int8)) {
            return static_cast<float>(aValue / 255.0);
        }
        if ((aType == Type_Uint16) || (aType == Type_Int16)) {
            return static_cast<float>(aValue / 65535.0);
        }
        return static_cast<float>(aValue);
    }

    // a value of a vertex, where its property says : its position, its normal, its color
    static void storeVertexValue(const Slots& aSlots, int32_t aProperty, Type aType, double aValue, float* apoVertex) {
        for (size_t axis = 0U; axis < 3U; ++axis) {
            if (aSlots.position[axis] == aProperty) {
                apoVertex[axis] = static_cast<float>(aValue);
            }
            if (aSlots.normal[axis] == aProperty) {
                apoVertex[3U + axis] = static_cast<float>(aValue);
            }
            if (aSlots.color[axis] == aProperty) {
                apoVertex[6U + axis] = colorOf(aType, aValue);
            }
        }
    }
};

}  // namespace mesh
}  // namespace ez
