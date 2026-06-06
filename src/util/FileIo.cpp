#include "stscr/util/FileIo.h"

#include <fstream>
#include <sstream>

namespace stscr::util {

TextReadResult read_text_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return {false, {}, "failed to open text file: " + path.string()};
    }

    std::ostringstream contents;
    contents << input.rdbuf();
    if (!input.good() && !input.eof()) {
        return {false, {}, "failed while reading text file: " + path.string()};
    }

    return {true, contents.str(), {}};
}

BinaryReadResult read_binary_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return {false, {}, "failed to open binary file: " + path.string()};
    }

    input.seekg(0, std::ios::end);
    const auto size = input.tellg();
    if (size < 0) {
        return {false, {}, "failed to determine file size: " + path.string()};
    }
    input.seekg(0, std::ios::beg);

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    if (!input.good() && !input.eof()) {
        return {false, {}, "failed while reading binary file: " + path.string()};
    }

    return {true, std::move(bytes), {}};
}

WriteResult write_binary_file(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        return {false, "failed to open output file: " + path.string()};
    }

    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    if (!output) {
        return {false, "failed while writing output file: " + path.string()};
    }

    return {true, {}};
}

}  // namespace stscr::util
