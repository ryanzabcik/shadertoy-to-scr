#include "stscr/package/Package.h"

#include "stscr/util/FileIo.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace stscr::package {

namespace {

constexpr std::array<char, 8> kPayloadMagic = {'S', 'T', 'S', 'C', 'R', 'P', 'K', 'G'};
constexpr std::array<char, 8> kFooterMagic = {'S', 'T', 'S', 'C', 'R', 'F', 'T', 'R'};
constexpr std::uint32_t kPackageVersion = 3;
constexpr std::size_t kFooterSize = 16;

void append_u32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xffU));
    }
}

void append_u64(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
    for (int shift = 0; shift < 64; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xffU));
    }
}

std::uint32_t read_u32(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    std::uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        value |= static_cast<std::uint32_t>(bytes[offset++]) << shift;
    }
    return value;
}

std::uint64_t read_u64(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    std::uint64_t value = 0;
    for (int shift = 0; shift < 64; shift += 8) {
        value |= static_cast<std::uint64_t>(bytes[offset++]) << shift;
    }
    return value;
}

bool bytes_match(const std::vector<std::uint8_t>& bytes, std::size_t offset, const std::array<char, 8>& magic) {
    if (offset + magic.size() > bytes.size()) {
        return false;
    }
    return std::memcmp(bytes.data() + offset, magic.data(), magic.size()) == 0;
}

float sanitize_render_scale(float scale) {
    if (!std::isfinite(scale) || scale <= 0.0f) {
        return 1.0f;
    }
    return std::clamp(scale, 0.25f, 1.0f);
}

std::vector<std::uint8_t> serialize_package(const ShaderPackage& package) {
    std::vector<std::uint8_t> payload;
    payload.reserve(32 + package.shader_source.size());
    payload.insert(payload.end(), kPayloadMagic.begin(), kPayloadMagic.end());
    append_u32(payload, kPackageVersion);
    append_u64(payload, static_cast<std::uint64_t>(package.shader_source.size()));
    payload.insert(payload.end(), package.shader_source.begin(), package.shader_source.end());
    append_u32(payload, static_cast<std::uint32_t>(package.frame_limit.mode));
    append_u32(payload, package.frame_limit.target_fps);
    std::uint32_t scale_bits = 0;
    const float sanitized_scale = sanitize_render_scale(package.render_scale);
    std::memcpy(&scale_bits, &sanitized_scale, sizeof(scale_bits));
    append_u32(payload, scale_bits);
    return payload;
}

bool is_supported_version(std::uint32_t version) {
    return version >= 1 && version <= 3;
}

FrameLimitMode frame_limit_mode_from_u32(std::uint32_t value) {
    switch (value) {
        case static_cast<std::uint32_t>(FrameLimitMode::Fixed):
            return FrameLimitMode::Fixed;
        case static_cast<std::uint32_t>(FrameLimitMode::Unlocked):
            return FrameLimitMode::Unlocked;
        default:
            return FrameLimitMode::Display;
    }
}

}  // namespace

PackageWriteResult append_package_to_executable(
    const std::filesystem::path& runtime_executable,
    const std::filesystem::path& output_scr,
    const ShaderPackage& package) {
    if (package.shader_source.empty()) {
        return {false, "cannot package an empty shader"};
    }

    auto runtime = util::read_binary_file(runtime_executable);
    if (!runtime.ok) {
        return {false, runtime.error};
    }

    auto payload = serialize_package(package);
    auto output = std::move(runtime.bytes);
    output.insert(output.end(), payload.begin(), payload.end());
    output.insert(output.end(), kFooterMagic.begin(), kFooterMagic.end());
    append_u64(output, static_cast<std::uint64_t>(payload.size()));

    auto written = util::write_binary_file(output_scr, output);
    if (!written.ok) {
        return {false, written.error};
    }

    return {true, {}};
}

PackageReadResult read_package_from_executable(const std::filesystem::path& executable) {
    auto file = util::read_binary_file(executable);
    if (!file.ok) {
        return {false, {}, file.error};
    }

    const auto& bytes = file.bytes;
    if (bytes.size() < kFooterSize) {
        return {false, {}, "executable is too small to contain a shader package"};
    }

    const auto footer_offset = bytes.size() - kFooterSize;
    if (!bytes_match(bytes, footer_offset, kFooterMagic)) {
        return {false, {}, "no shader package footer found"};
    }

    const auto payload_size = read_u64(bytes, footer_offset + kFooterMagic.size());
    if (payload_size > footer_offset) {
        return {false, {}, "shader package footer contains an invalid payload size"};
    }

    const auto payload_offset = footer_offset - static_cast<std::size_t>(payload_size);
    if (!bytes_match(bytes, payload_offset, kPayloadMagic)) {
        return {false, {}, "shader package payload has an invalid magic header"};
    }

    auto cursor = payload_offset + kPayloadMagic.size();
    if (cursor + 12 > footer_offset) {
        return {false, {}, "shader package payload is truncated"};
    }

    const auto version = read_u32(bytes, cursor);
    cursor += 4;
    if (!is_supported_version(version)) {
        return {false, {}, "unsupported shader package version"};
    }

    const auto shader_size = read_u64(bytes, cursor);
    cursor += 8;
    if (shader_size > footer_offset - cursor) {
        return {false, {}, "shader source length exceeds package payload"};
    }

    ShaderPackage package;
    package.shader_source.assign(
        reinterpret_cast<const char*>(bytes.data() + cursor),
        static_cast<std::size_t>(shader_size));
    cursor += static_cast<std::size_t>(shader_size);

    if (version >= 2) {
        if (cursor + 8 > footer_offset) {
            return {false, {}, "shader package frame limit metadata is truncated"};
        }
        package.frame_limit.mode = frame_limit_mode_from_u32(read_u32(bytes, cursor));
        cursor += 4;
        package.frame_limit.target_fps = read_u32(bytes, cursor);
        cursor += 4;
        if (package.frame_limit.mode != FrameLimitMode::Fixed) {
            package.frame_limit.target_fps = 0;
        }
    }
    if (version >= 3) {
        if (cursor + 4 > footer_offset) {
            return {false, {}, "shader package render scale metadata is truncated"};
        }
        const std::uint32_t scale_bits = read_u32(bytes, cursor);
        float scale = 1.0f;
        std::memcpy(&scale, &scale_bits, sizeof(scale));
        package.render_scale = sanitize_render_scale(scale);
    }
    return {true, std::move(package), {}};
}

std::string default_shader_source() {
    return R"(void mainImage(out vec4 fragColor, in vec2 fragCoord) {
    vec2 uv = fragCoord / iResolution.xy;
    vec3 color = 0.5 + 0.5 * cos(iTime + uv.xyx + vec3(0.0, 2.0, 4.0));
    fragColor = vec4(color, 1.0);
})";
}

}  // namespace stscr::package
