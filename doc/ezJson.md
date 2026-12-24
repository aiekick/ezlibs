# ezJson

A JSON value, read and written, in one header : `include/ezlibs/ezJson.hpp`, namespace `ez::json`, C++11, no exception.

- Any valid JSON text is read : the whole grammar, `\uXXXX` escapes and surrogate pairs included. Anything else is
  refused with a message and the byte where reading stopped ; the value given is left as it was.
- A nesting deeper than 64 is refused : a hostile text cannot exhaust the stack.
- An integer is kept exact while it fits an `int64_t` ; numbers are read and written with the classic locale.
- Values are written compact ; object keys keep the order they were written in.
- A file is read whole (`parseFile`).
- The members of an object are read with a default for what is absent or of another type (`getNumber`,
  `getInteger`, `getBool`, `getString`) ; `get` gives a null value for an absent member.

ezMcp uses it under its own names (`ez::mcp::JsonValue`, `JsonError`, `JsonType`).

```cpp
#include <ezlibs/ezJson.hpp>

ez::json::Value root;
ez::json::Error error;
if (!ez::json::Value::parseFile("scene.gltf", root, error)) {
    printf("%s at %zu\n", error.message.c_str(), error.offset);
}
const auto version = root.get("asset").getString("version", "");
const auto scene = root.getInteger("scene", 0);

auto made = ez::json::Value::makeObject();
made.set("name", ez::json::Value::makeString("mesh"));
const std::string text = made.dump();  // {"name":"mesh"}
```
