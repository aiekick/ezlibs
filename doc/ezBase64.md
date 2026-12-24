# ezBase64

Base64 (RFC 4648, the standard alphabet) in one header : `include/ezlibs/ezBase64.hpp`, namespace `ez::base64`, C++11.

- `encode(bytes)` : the text, padded.
- `decode(text, bytes)` : the bytes, the padding there or not. A character out of the alphabet, a padding before the
  end, a padded text that is no whole quad, or one character alone at its end : refused, the bytes left as they were.

ezMcp encodes the images of its tool results with it ; a glTF reader decodes the buffers of its `data:` URIs.

```cpp
#include <ezlibs/ezBase64.hpp>

const std::string text = ez::base64::encode(std::vector<uint8_t>{'f', 'o', 'o'});  // "Zm9v"
std::vector<uint8_t> bytes;
const bool read = ez::base64::decode("Zm9vYg", bytes);  // true, "foob"
```
