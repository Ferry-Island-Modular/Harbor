#pragma once

#include <filesystem>
#include <string>

namespace fim::dsp {

// A path as UTF-8 text, for diagnostics. Use this instead of streaming a
// path or calling .string(): on Windows both convert through the ANSI code
// page and MSVC throws on characters it cannot represent.
inline std::string PathToUtf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

}  // namespace fim::dsp
