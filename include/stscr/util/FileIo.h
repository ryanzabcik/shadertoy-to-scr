#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace stscr::util {

struct TextReadResult {
    bool ok = false;
    std::string text;
    std::string error;
};

struct BinaryReadResult {
    bool ok = false;
    std::vector<std::uint8_t> bytes;
    std::string error;
};

struct WriteResult {
    bool ok = false;
    std::string error;
};

TextReadResult read_text_file(const std::filesystem::path& path);
BinaryReadResult read_binary_file(const std::filesystem::path& path);
WriteResult write_binary_file(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes);

}  // namespace stscr::util
