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

// ezMcp is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// The JSON value ezMcp reads and writes : the one of ezJson, under the names
// ezMcp has always given it.

#include "../ezJson.hpp"

namespace ez {
namespace mcp {

typedef json::Type JsonType;
const JsonType JsonType_Null = json::Type_Null;
const JsonType JsonType_Array = json::Type_Array;
const JsonType JsonType_Bool = json::Type_Bool;
const JsonType JsonType_Number = json::Type_Number;
const JsonType JsonType_Object = json::Type_Object;
const JsonType JsonType_String = json::Type_String;
typedef json::Error JsonError;
typedef json::Value JsonValue;

}  // namespace mcp
}  // namespace ez
