#include "stscr/package/Package.h"
#include "stscr/shader/ShadertoyTranslator.h"
#include "stscr/util/FileIo.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

void print_usage() {
    std::cerr
        << "Usage:\n"
        << "  stscr_packager --shader <shader.frag> [--runtime <runtime.exe>] [--output <shader.scr>] [--fps <rate>|--unlock-fps] [--scale <0.25-1.0>]\n"
        << "  stscr_packager <shader.frag> [--runtime <runtime.exe>] [--output <shader.scr>] [--fps <rate>|--unlock-fps] [--scale <0.25-1.0>]\n"
        << "\n"
        << "Defaults:\n"
        << "  --runtime resolves to stscr_runtime.exe in the same directory as stscr_packager.exe.\n"
        << "  --output resolves to the shader path with a .scr extension.\n"
        << "  frame rate syncs to the display unless --fps or --unlock-fps is set.\n"
        << "  --scale defaults to 1.0 (native resolution).\n"
        << "\n"
        << "The shader must define Shadertoy's mainImage(out vec4 fragColor, in vec2 fragCoord).\n";
}

struct Arguments {
    std::filesystem::path runtime;
    std::filesystem::path shader;
    std::filesystem::path output;
    stscr::package::FrameLimit frame_limit;
    float render_scale = 1.0f;
};

bool parse_scale(const std::string& value, float& scale) {
    std::size_t parsed = 0;
    float result = 1.0f;
    try {
        result = std::stof(value, &parsed);
    } catch (...) {
        return false;
    }

    if (parsed != value.size() || !std::isfinite(result) || result < 0.25f || result > 1.0f) {
        return false;
    }

    scale = result;
    return true;
}

bool parse_fps(const std::string& value, std::uint32_t& fps) {
    std::size_t parsed = 0;
    unsigned long result = 0;
    try {
        result = std::stoul(value, &parsed, 10);
    } catch (...) {
        return false;
    }

    if (parsed != value.size() || result == 0 || result > 1000) {
        return false;
    }

    fps = static_cast<std::uint32_t>(result);
    return true;
}

std::filesystem::path executable_directory(char** argv) {
#if defined(_WIN32)
    std::vector<wchar_t> buffer(MAX_PATH);
    while (true) {
        const DWORD size = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (size == 0) {
            break;
        }
        if (size < buffer.size()) {
            return std::filesystem::path(std::wstring(buffer.data(), size)).parent_path();
        }
        buffer.resize(buffer.size() * 2);
    }
#endif

    std::error_code error;
    auto executable = std::filesystem::absolute(argv[0], error);
    if (error) {
        executable = argv[0];
    }
    return executable.parent_path();
}

bool parse_arguments(int argc, char** argv, Arguments& arguments) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto require_value = [&](std::filesystem::path& target) -> bool {
            if (i + 1 >= argc) {
                return false;
            }
            target = argv[++i];
            return true;
        };

        if (arg == "--runtime") {
            if (!require_value(arguments.runtime)) {
                return false;
            }
        } else if (arg == "--shader") {
            if (!require_value(arguments.shader)) {
                return false;
            }
        } else if (arg == "--output") {
            if (!require_value(arguments.output)) {
                return false;
            }
        } else if (arg == "--fps") {
            if (i + 1 >= argc) {
                return false;
            }
            std::uint32_t fps = 0;
            if (!parse_fps(argv[++i], fps) ||
                arguments.frame_limit.mode == stscr::package::FrameLimitMode::Unlocked) {
                return false;
            }
            arguments.frame_limit.mode = stscr::package::FrameLimitMode::Fixed;
            arguments.frame_limit.target_fps = fps;
        } else if (arg == "--unlock-fps") {
            if (arguments.frame_limit.mode == stscr::package::FrameLimitMode::Fixed) {
                return false;
            }
            arguments.frame_limit.mode = stscr::package::FrameLimitMode::Unlocked;
            arguments.frame_limit.target_fps = 0;
        } else if (arg == "--scale") {
            if (i + 1 >= argc) {
                return false;
            }
            float scale = 1.0f;
            if (!parse_scale(argv[++i], scale)) {
                return false;
            }
            arguments.render_scale = scale;
        } else if (arg == "--help" || arg == "-h") {
            return false;
        } else if (!arg.empty() && arg[0] != '-' && arguments.shader.empty()) {
            arguments.shader = arg;
        } else {
            return false;
        }
    }

    if (arguments.shader.empty()) {
        return false;
    }

    if (arguments.runtime.empty()) {
        arguments.runtime = executable_directory(argv) / "stscr_runtime.exe";
    }

    if (arguments.output.empty()) {
        arguments.output = arguments.shader;
        arguments.output.replace_extension(".scr");
    }

    return true;
}

bool validate_resolved_arguments(const Arguments& arguments) {
    if (!std::filesystem::exists(arguments.runtime)) {
        std::cerr << "error: runtime executable was not found at " << arguments.runtime.string() << '\n'
                  << "       pass --runtime <runtime.exe> to choose it manually.\n";
        return false;
    }
    if (!std::filesystem::exists(arguments.shader)) {
        std::cerr << "error: shader file was not found at " << arguments.shader.string() << '\n'
                  << "       pass --shader <shader.frag> to choose it manually.\n";
        return false;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Arguments arguments;
    if (!parse_arguments(argc, argv, arguments)) {
        print_usage();
        return 2;
    }

    if (!validate_resolved_arguments(arguments)) {
        return 1;
    }

    const auto shader_file = stscr::util::read_text_file(arguments.shader);
    if (!shader_file.ok) {
        std::cerr << "error: " << shader_file.error << '\n';
        return 1;
    }

    const auto translated = stscr::shader::translate_fragment_shader(shader_file.text);
    if (!translated.ok) {
        std::cerr << "error: " << translated.error << '\n';
        return 1;
    }

    const stscr::package::ShaderPackage package{translated.glsl_source, arguments.frame_limit, arguments.render_scale};
    const auto written = stscr::package::append_package_to_executable(arguments.runtime, arguments.output, package);
    if (!written.ok) {
        std::cerr << "error: " << written.error << '\n';
        return 1;
    }

    std::cout << "wrote " << arguments.output.string() << '\n';
    return 0;
}
