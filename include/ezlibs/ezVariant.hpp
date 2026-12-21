#pragma once

#ifndef EZ_TOOLS_VARIANT
#define EZ_TOOLS_VARIANT
#endif  // EZ_TOOLS_VARIANT

/*
MIT License

Copyright (c) 2014-2024 Stephane Cuillerdier (aka aiekick)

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

// ezVariant is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

#include <set>
#include <string>
#include <vector>
#include <cstdio>
#include <locale>
#include <sstream>
#include <cstdint>

namespace ez {

template <typename T>
class variant {
private:
    // the leading number of a text, written with a dot whatever the locale : 0 when the text starts with none.
    // what atof / atoi read, without their dependence on the c locale of the process
    template <typename N>
    static N m_readNumber(const std::string& vText) {
        std::istringstream stream(vText);
        stream.imbue(std::locale::classic());
        N res = 0;
        if (!(stream >> res)) {
            return 0;
        }
        return res;
    }

    std::string inputtype;  // type of input data
    std::string datatype;   // real type corresponding to the data

    std::string string_value;
    bool bool_value = false;
    int int_value = 0;
    float float_value = 0.0f;
    double double_value = 0.0;
    long long_value = 0;
    uint32_t uint32_t_value = 0;
    uint64_t uint64_t_value = 0;
#ifdef EZ_TOOLS_VEC2
    math::vec2<T> point_value;
#endif
#ifdef EZ_TOOLS_VEC3
    math::vec3<T> v3_value;
#endif
#ifdef EZ_TOOLS_VEC4
    math::vec4<T> rect_value;
#endif
#ifdef EZ_TOOLS_AABB
    math::AABB<T> aabb_value;
#endif
#ifdef EZ_TOOLS_AABBCC
    math::AABBCC<T> aabbcc_value;
#endif
    std::vector<float> vector_float_value;
    std::vector<double> vector_double_value;
    std::vector<std::string> vector_string_value;
    std::set<std::string> set_string_value;

public:
    variant() {
        bool_value = false;
        int_value = 0;
        float_value = 0.0f;
        double_value = 0.0;
        long_value = 0;
        uint32_t_value = 0;
    }
    variant(const int& v) {
        int_value = v;
        inputtype = "int";
        datatype = inputtype;
    }
    variant(const long& v) {
        long_value = v;
        inputtype = "long";
        datatype = inputtype;
    }
    variant(const uint64_t& v) {
        uint64_t_value = v;
        inputtype = "uint64_t";
        datatype = inputtype;
    }
    variant(const uint32_t& v) {
        uint32_t_value = v;
        inputtype = "uint32_t";
        datatype = inputtype;
    }
    variant(const float& v) {
        float_value = v;
        inputtype = "float";
        datatype = inputtype;
    }
    variant(const double& v) {
        double_value = v;
        inputtype = "double";
        datatype = inputtype;
    }
    variant(const std::string& v, const std::string& dt) {
        string_value = v;
        inputtype = "string";
        datatype = dt;
    }
    variant(const std::string& v) {
        string_value = v;
        inputtype = "string";
        datatype = inputtype;
    }
    variant(const bool v) {
        bool_value = v;
        inputtype = "bool";
        datatype = inputtype;
    }
#ifdef EZ_TOOLS_VEC2
    variant(const math::vec2<T>& c) {
        point_value = c;
        inputtype = "math::vec2";
        datatype = inputtype;
    }
#endif
#ifdef EZ_TOOLS_VEC3
    variant(const math::vec3<T>& c) {
        v3_value = c;
        inputtype = "math::vec3";
        datatype = inputtype;
    }
#endif
#ifdef EZ_TOOLS_VEC4
    variant(const math::vec4<T>& c) {
        rect_value = c;
        inputtype = "math::vec4";
        datatype = inputtype;
    }
#endif
#ifdef EZ_TOOLS_AABB
    variant(const math::AABB<T>& c) {
        aabb_value = c;
        inputtype = "math::AABB";
        datatype = inputtype;
    }
#endif
#ifdef EZ_TOOLS_AABBCC
    variant(const math::AABBCC<T>& c) {
        aabb_value = c;
        inputtype = "math::AABBCC";
        datatype = inputtype;
    }
#endif
    variant(const std::vector<double>& c) {
        vector_double_value = c;
        inputtype = "vectorDouble";
        datatype = inputtype;
    }
    variant(const std::vector<float>& c) {
        vector_float_value = c;
        inputtype = "vectorFloat";
        datatype = inputtype;
    }
    variant(const std::vector<std::string>& c) {
        vector_string_value = c;
        inputtype = "vectorString";
        datatype = inputtype;
    }
    variant(const std::set<std::string>& c) {
        set_string_value = c;
        inputtype = "setString";
        datatype = inputtype;
    }
    std::string GetInputType() const {
        return inputtype;
    }
    std::string GetDataType() const {
        return datatype;
    }
    void setCustomDataType(const std::string& vDataType) {
        datatype = vDataType;
    }
    bool operator==(variant<T> v) {
        if (inputtype == v.inputtype) {
#ifdef EZ_TOOLS_VEC4
            if (inputtype == "math::vec4") {
                return rect_value == v.rect_value;
            }
#endif
#ifdef EZ_TOOLS_VEC3
            if (inputtype == "math::vec3") {
                return v3_value == v.v3_value;
            }
#endif
#ifdef EZ_TOOLS_VEC2
            if (inputtype == "math::vec2") {
                return point_value == v.point_value;
            }
#endif
#ifdef EZ_TOOLS_AABB
            if (inputtype == "math::AABB")
                return aabb_value == v.aabb_value;
#endif
#ifdef EZ_TOOLS_AABBCC
            if (inputtype == "math::AABBCC")
                return aabbcc_value == v.aabbcc_value;
#endif
            if (inputtype == "bool") {
                return bool_value == v.bool_value;
            }
            if (inputtype == "float") {
                return ez::math::isEqual(float_value, v.float_value);
            }
            if (inputtype == "double") {
                return ez::math::isEqual(double_value, v.double_value);
            }
            if (inputtype == "int") {
                return int_value == v.int_value;
            }
            if (inputtype == "long") {
                return long_value == v.long_value;
            }
            if (inputtype == "uint32_t") {
                return uint32_t_value == v.uint32_t_value;
            }
            if (inputtype == "uint64_t") {
                return uint64_t_value == v.uint64_t_value;
            }
            return string_value == v.string_value;
        }
        return false;
    }

    /*uint64_t GetU64(bool *success = 0)
    {
        if (inputtype == "string")
        {
            uint64_t tmp = 0;

#ifdef _MSC_VER
            int res = sscanf_s(string_value.c_str(), "%lu64", &tmp);
#else
            int res = sscanf(string_value.c_str(), "%lu64", &tmp);
#endif
            if (success)
            {
                if (res <= 0) *success = false;
                else *success = true;
            }

            //tmp = StringToNumber<size_t>(string_value);
            return tmp;
        }
        return uint64_t_value;
    }*/

    uint32_t GetU(bool* success = nullptr) const {
        if (inputtype == "string") {
            uint32_t tmp = 0;

#ifdef _MSC_VER
            const int res = sscanf_s(string_value.c_str(), "%u", &tmp);
#else
            int res = sscanf(string_value.c_str(), "%u", &tmp);
#endif
            if (success) {
                *success = res > 0;
            }

            // tmp = StringToNumber<size_t>(string_value);
            return tmp;
        }
        return uint32_t_value;
    }

    std::string GetS(char c = ';', const char* prec = "%.6f") {
#ifdef EZ_TOOLS_VEC4
        if (inputtype == "math::vec4") {
            return str::toStr(rect_value.x) + c + str::toStr(rect_value.y) + c + str::toStr(rect_value.z) + c + str::toStr(rect_value.w);
        }
#endif
#ifdef EZ_TOOLS_VEC3
        if (inputtype == "math::vec3") {
            return str::toStr(v3_value.x) + c + str::toStr(v3_value.y) + c + str::toStr(v3_value.z);
        }
#endif
#ifdef EZ_TOOLS_VEC2
        if (inputtype == "math::vec2") {
            return str::toStr(point_value.x) + c + str::toStr(point_value.y);
        }
#endif
#ifdef EZ_TOOLS_AABB
        if (inputtype == "math::AABB") {
            return str::toStr(aabb_value.lowerBound.x) + c + str::toStr(aabb_value.lowerBound.y) + c + str::toStr(aabb_value.upperBound.x) + c +
                str::toStr(aabb_value.upperBound.y);
        }
        #endif
        if (inputtype == "bool") {
            return (bool_value ? "true" : "false");
        }
        if (inputtype == "float") {
            return str::toStr(float_value);
        }
        if (inputtype == "vectorFloat") {
            std::string str;
            for (auto f : vector_float_value) {
                if (!str.empty()) {
                    str += c;
                }
                str += str::toStr(prec, f);
            }
            return str;
        }
        if (inputtype == "vectorDouble") {
            std::string str;
            for (auto f : vector_double_value) {
                if (!str.empty()) {
                    str += c;
                }
                str += str::toStr(prec, f);
            }
            return str;
        }
        if (inputtype == "double") {
            return str::toStr(double_value);
        }
        if (inputtype == "int") {
            return str::toStr(int_value);
        }
        if (inputtype == "long") {
            return str::toStr(long_value);
        }
        if (inputtype == "uint32_t") {
            return str::toStr(uint32_t_value);
        }
        return string_value;
    }
#ifdef EZ_TOOLS_VEC2
    math::vec2<T> GetV2(char c = ';') {
        if (inputtype == "string") {
            return math::vec2<T>(string_value, c);
        } else if (inputtype == "vectorString") {
        }
        return point_value;
    }
#endif
#ifdef EZ_TOOLS_VEC3
    math::vec3<T> GetV3(char c = ';') {
        if (inputtype == "string") {
            return math::vec3<T>(string_value, c);
        } else if (inputtype == "vectorString") {
        }
        return v3_value;
    }
#endif
#ifdef EZ_TOOLS_VEC4
    math::vec4<T> GetV4(char c = ';') {
        if (inputtype == "string") {
            return math::vec4<T>(string_value, c, 4, 0);  //-V112
        } else if (inputtype == "vectorString") {
        }
        return rect_value;
    }
#endif
#ifdef EZ_TOOLS_AABB
    math::AABB<T> GetAABB(char c = ';') {
        if (inputtype == "string") {
            return math::AABB<T>(string_value, c);
        }
        return aabb_value;
    }
#endif
    std::vector<float> GetVectorFloat(char c = ';') const {
        if (inputtype == "string") {
            return str::stringToNumberVector<float>(string_value, c);
        }
        return vector_float_value;
    }
    std::vector<double> GetVectorDouble(char c = ';') const {
        if (inputtype == "string") {
            return str::stringToNumberVector<double>(string_value, c);
        }
        return vector_double_value;
    }
    std::vector<T> GetVectorType(char c = ';') {
        if (inputtype == "string") {
            return str::stringToNumberVector<T>(string_value, c);
        }
        return vector_float_value;
    }
    std::vector<std::string> GetVectorString(char c = ';') const {
        if (inputtype == "string") {
            return str::splitStringToVector(string_value, c);
        }
        return vector_string_value;
    }
    std::set<std::string> GetSetString(char c = ';') const {
        if (inputtype == "string") {
            return str::splitStringToSet(string_value, c);
        }
        return set_string_value;
    }
    // the number is read with a dot, whatever the locale of the app, which is left as it is.
    // vLocalToRetablish is kept for the callers, it has nothing left to restore
    float GetF(const char* vLocalToRetablish = nullptr) const {
        (void)vLocalToRetablish;
        if (inputtype == "string") {
            return m_readNumber<float>(string_value);
        }
        return float_value;
    }
    // the number is read with a dot, whatever the locale of the app, which is left as it is.
    // vLocalToRetablish is kept for the callers, it has nothing left to restore
    double GetD(const char* vLocalToRetablish = nullptr) const {
        (void)vLocalToRetablish;
        if (inputtype == "string") {
            return m_readNumber<double>(string_value);
        }
        return double_value;
    }
    // the number is read with a dot, whatever the locale of the app, which is left as it is.
    // vLocalToRetablish is kept for the callers, it has nothing left to restore
    int GetI(const char* vLocalToRetablish = nullptr) const {
        (void)vLocalToRetablish;
        if (inputtype == "string") {
            return m_readNumber<int>(string_value);
        }
        return int_value;
    }
    // the number is read with a dot, whatever the locale of the app, which is left as it is.
    // vLocalToRetablish is kept for the callers, it has nothing left to restore
    long GetL(const char* vLocalToRetablish = nullptr) const {
        (void)vLocalToRetablish;
        if (inputtype == "string") {
            return m_readNumber<long>(string_value);
        }
        return long_value;
    }
    bool GetB() const {
        if (inputtype == "string") {
            if (string_value == "true" || string_value == "1") {
                return true;
            } else {
                return false;
            }
        } else {
            return bool_value;
        }
    }
};

typedef variant<float> fvariant;   // utile pour le type de renvoi des math::vec2,3,4 et math::AABB
typedef variant<double> dvariant;  // utile pour le type de renvoi des math::vec2,3,4 et math::AABB
typedef variant<size_t> uvariant;
typedef variant<int> ivariant;

}  // namespace ez
