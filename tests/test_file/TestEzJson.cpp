#include <TestEzJson.h>

#include <ezlibs/ezCTest.hpp>
#include <ezlibs/ezJson.hpp>
#include <ezlibs/ezMcp/json.hpp>

#include <cstdio>
#include <fstream>
#include <string>

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

// a text read : each type, the members of an object in their order, the items of an array
bool TestEzJson_Parse() {
    ez::json::Value root;
    ez::json::Error error;
    CTEST_ASSERT(ez::json::Value::parse(R"({"name":"Bob","age":25,"size":1.75,"friends":["Alice","Marc"],"active":true,"none":null})", root, error));
    CTEST_ASSERT(root.isObject() && (root.size() == 6U));
    CTEST_ASSERT(root.keyAt(0U) == "name");
    CTEST_ASSERT(root.get("name").asString() == "Bob");
    CTEST_ASSERT(root.get("age").isInteger() && (root.get("age").asInteger() == 25));
    CTEST_ASSERT(root.get("size").isNumber() && (root.get("size").asNumber() == 1.75));
    CTEST_ASSERT(root.get("friends").isArray() && (root.get("friends").at(1U).asString() == "Marc"));
    CTEST_ASSERT(root.get("active").asBool());
    CTEST_ASSERT(root.get("none").isNull());
    // a member absent is a null value
    CTEST_ASSERT(root.get("missing").isNull() && (root.find("missing") == nullptr));
    return true;
}

// a value made, written, read back : the same text
bool TestEzJson_RoundTrip() {
    auto root = ez::json::Value::makeObject();
    root.set("city", ez::json::Value::makeString("Lyon \"\xC3\xA9t\xC3\xA9\"\n"));
    auto items = ez::json::Value::makeArray();
    items.push(ez::json::Value::makeInteger(-3)).push(ez::json::Value::makeNumber(0.1)).push(ez::json::Value::makeBool(false));
    root.set("items", items);
    const auto text = root.dump();
    ez::json::Value back;
    ez::json::Error error;
    CTEST_ASSERT(ez::json::Value::parse(text, back, error));
    CTEST_ASSERT(back.dump() == text);
    CTEST_ASSERT(back.get("city").asString() == "Lyon \"\xC3\xA9t\xC3\xA9\"\n");
    CTEST_ASSERT(back.get("items").at(1U).asNumber() == 0.1);
    return true;
}

// a text that is no JSON is refused, the value left as it was, the byte where reading stopped said
bool TestEzJson_Refusals() {
    auto value = ez::json::Value::makeString("kept");
    ez::json::Error error;
    CTEST_ASSERT(!ez::json::Value::parse(R"({"a":1,})", value, error));
    CTEST_ASSERT(value.asString() == "kept");
    CTEST_ASSERT(!error.message.empty() && (error.offset == 7U));
    CTEST_ASSERT(!ez::json::Value::parse("[1, 2] 3", value, error));
    CTEST_ASSERT(!ez::json::Value::parse("", value, error));
    return true;
}

// the members read as a type : their value, or the default when absent or of another type
bool TestEzJson_TypedMembers() {
    ez::json::Value root;
    ez::json::Error error;
    CTEST_ASSERT(ez::json::Value::parse(R"({"count":3,"scale":0.5,"name":"mesh","flag":true})", root, error));
    CTEST_ASSERT(root.getInteger("count", -1) == 3);
    CTEST_ASSERT(root.getNumber("count", -1.0) == 3.0);
    CTEST_ASSERT(root.getNumber("scale", -1.0) == 0.5);
    CTEST_ASSERT(root.getString("name", "none") == "mesh");
    CTEST_ASSERT(root.getBool("flag", false));
    CTEST_ASSERT(root.getInteger("absent", 7) == 7);
    CTEST_ASSERT(root.getNumber("name", 2.5) == 2.5);
    CTEST_ASSERT(root.getString("count", "none") == "none");
    CTEST_ASSERT(!root.getBool("scale", false));
    // an array has no member : the defaults
    CTEST_ASSERT(ez::json::Value::makeArray().getInteger("count", 9) == 9);
    return true;
}

// a file is read whole ; a file that is not there is said
bool TestEzJson_ParseFile() {
    const std::string path = "TestEzJson_ParseFile.json";
    {
        std::ofstream file(path, std::ios::out | std::ios::binary);
        file << "{\n  \"asset\": {\"version\": \"2.0\"},\n  \"scene\": 0\n}\n";
    }
    ez::json::Value root;
    ez::json::Error error;
    CTEST_ASSERT(ez::json::Value::parseFile(path, root, error));
    CTEST_ASSERT(root.get("asset").getString("version", "") == "2.0");
    CTEST_ASSERT(root.getInteger("scene", -1) == 0);
    std::remove(path.c_str());
    CTEST_ASSERT(!ez::json::Value::parseFile(path, root, error));
    CTEST_ASSERT(error.message.find(path) != std::string::npos);
    return true;
}

// the value of ezMcp is the one of ezJson : one type under two names
bool TestEzJson_SameAsMcp() {
    ez::mcp::JsonValue value = ez::json::Value::makeInteger(4);
    const ez::json::Value& same = value;
    CTEST_ASSERT(same.asInteger() == 4);
    CTEST_ASSERT(value.getType() == ez::mcp::JsonType_Number);
    CTEST_ASSERT(ez::mcp::JsonType_Number == ez::json::Type_Number);
    return true;
}

////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////

#define IfTestExist(v)            \
    if (vTest == std::string(#v)) \
    return v()

bool TestEzJson(const std::string& vTest) {
    IfTestExist(TestEzJson_Parse);
    else IfTestExist(TestEzJson_RoundTrip);
    else IfTestExist(TestEzJson_Refusals);
    else IfTestExist(TestEzJson_TypedMembers);
    else IfTestExist(TestEzJson_ParseFile);
    else IfTestExist(TestEzJson_SameAsMcp);
    return false;
}
