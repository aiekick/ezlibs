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

// ezBase64 is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// Base64 (RFC 4648, the standard alphabet) : bytes written padded, a text read
// back with or without its padding ; a text that is no base64 is refused, never
// read in part.

// the guard beside the pragma : an amalgamated header (ezMcp) inlines this
// file without its pragma, and a unit that includes both reads it once
#ifndef EZ_BASE64_HPP
#define EZ_BASE64_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ez {
namespace base64 {

// the text of the bytes, padded
inline std::string encode(const std::vector<uint8_t>& aBytes) {
    static const char* const sAlphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((aBytes.size() + 2U) / 3U) * 4U);
    size_t idx = 0U;
    for (; (idx + 3U) <= aBytes.size(); idx += 3U) {
        const uint32_t triple = (static_cast<uint32_t>(aBytes[idx]) << 16U) | (static_cast<uint32_t>(aBytes[idx + 1U]) << 8U) | aBytes[idx + 2U];
        out += sAlphabet[(triple >> 18U) & 0x3FU];
        out += sAlphabet[(triple >> 12U) & 0x3FU];
        out += sAlphabet[(triple >> 6U) & 0x3FU];
        out += sAlphabet[triple & 0x3FU];
    }
    const size_t rest = aBytes.size() - idx;
    if (rest == 1U) {
        const uint32_t single = static_cast<uint32_t>(aBytes[idx]) << 16U;
        out += sAlphabet[(single >> 18U) & 0x3FU];
        out += sAlphabet[(single >> 12U) & 0x3FU];
        out += "==";
    } else if (rest == 2U) {
        const uint32_t pair = (static_cast<uint32_t>(aBytes[idx]) << 16U) | (static_cast<uint32_t>(aBytes[idx + 1U]) << 8U);
        out += sAlphabet[(pair >> 18U) & 0x3FU];
        out += sAlphabet[(pair >> 12U) & 0x3FU];
        out += sAlphabet[(pair >> 6U) & 0x3FU];
        out += '=';
    }
    return out;
}

// the value of a character of the alphabet, -1 for another one
inline int32_t valueOf(char aChr) {
    if ((aChr >= 'A') && (aChr <= 'Z')) {
        return aChr - 'A';
    }
    if ((aChr >= 'a') && (aChr <= 'z')) {
        return (aChr - 'a') + 26;
    }
    if ((aChr >= '0') && (aChr <= '9')) {
        return (aChr - '0') + 52;
    }
    if (aChr == '+') {
        return 62;
    }
    if (aChr == '/') {
        return 63;
    }
    return -1;
}

// the bytes of a text, its padding there or not : false, aoBytes untouched, for a character out of the alphabet, a
// padding before the end, or a length no text of bytes has (one character alone at its end)
inline bool decode(const std::string& aText, std::vector<uint8_t>& aoBytes) {
    size_t length = aText.size();
    size_t padding = 0U;
    while ((length > 0U) && (aText[length - 1U] == '=') && (padding < 2U)) {
        --length;
        ++padding;
    }
    if ((padding > 0U) && ((aText.size() % 4U) != 0U)) {
        return false;  // a padded text is whole quads
    }
    if ((length % 4U) == 1U) {
        return false;
    }
    std::vector<uint8_t> bytes;
    bytes.reserve((length * 3U) / 4U);
    uint32_t bits = 0U;
    uint32_t bitCount = 0U;
    for (size_t idx = 0U; idx < length; ++idx) {
        const auto value = valueOf(aText[idx]);
        if (value < 0) {
            return false;
        }
        bits = (bits << 6U) | static_cast<uint32_t>(value);
        bitCount += 6U;
        if (bitCount >= 8U) {
            bitCount -= 8U;
            bytes.push_back(static_cast<uint8_t>((bits >> bitCount) & 0xFFU));
        }
    }
    aoBytes.swap(bytes);
    return true;
}

}  // namespace base64
}  // namespace ez

#endif  // EZ_BASE64_HPP
