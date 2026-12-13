#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace stscr::package {

enum class FrameLimitMode : std::uint32_t {
    Display = 0,
    Fixed = 1,
    Unlocked = 2,
};

struct FrameLimit {
    FrameLimitMode mode = FrameLimitMode::Display;
    std::uint32_t target_fps = 0;
};

struct ShaderPackage {
    std::string shader_source;
    FrameLimit frame_limit;
    float render_scale = 1.0f;
};

struct PackageReadResult {
    bool ok = false;
    ShaderPackage package;
    std::string error;
};

struct PackageWriteResult {
    bool ok = false;
    std::string error;
};

PackageWriteResult append_package_to_executable(
    const std::filesystem::path& runtime_executable,
    const std::filesystem::path& output_scr,
    const ShaderPackage& package);

PackageReadResult read_package_from_executable(const std::filesystem::path& executable);

std::string default_shader_source();

}  // namespace stscr::package
