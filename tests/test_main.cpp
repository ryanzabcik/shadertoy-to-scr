#include "stscr/package/Package.h"
#include "stscr/shader/ShadertoyTranslator.h"
#include "stscr/util/FileIo.h"

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

void test_shader_translation() {
    const auto translated = stscr::shader::translate_fragment_shader(stscr::package::default_shader_source());
    expect(translated.ok, "default shader translates");
    expect(translated.glsl_source.find("#version 130") != std::string::npos, "translator adds GLSL version");
    expect(translated.glsl_source.find("mainImage(color, gl_FragCoord.xy)") != std::string::npos,
           "translator calls Shadertoy entry point");
    expect(translated.glsl_source.find("uniform sampler2D stscr_iChannel2D3") != std::string::npos,
           "translator declares texture channels");
    expect(translated.glsl_source.find("out vec4 stscr_FragColor") != std::string::npos,
           "translator declares explicit fragment output");
    expect(translated.glsl_source.find("gl_FragColor") == std::string::npos,
           "translator does not use deprecated fragment output");
    expect(translated.glsl_source.find("uniform vec4 iDate") != std::string::npos, "translator declares date");

    const auto empty = stscr::shader::translate_fragment_shader("");
    expect(!empty.ok, "empty shader is rejected");

    const auto missing_entry = stscr::shader::translate_fragment_shader("void main() {}");
    expect(!missing_entry.ok, "shader without mainImage is rejected");
}

void test_shader_with_channels() {
    const std::string source =
        "void mainImage(out vec4 fragColor, in vec2 fragCoord) {\n"
        "    vec2 uv = fragCoord / iResolution.xy;\n"
        "    fragColor = texture(iChannel0, uv) + textureLod(iChannel1, vec3(uv, 1.0), 0.0);\n"
        "}\n";

    const auto translated = stscr::shader::translate_fragment_shader(source);
    expect(translated.ok, "shader using channel and full builtin set translates");
    expect(translated.glsl_source.find("uniform sampler2D stscr_iChannel2D0") != std::string::npos,
           "translator keeps texture channels available");
    expect(translated.glsl_source.find("uniform samplerCube stscr_iChannelCube1") != std::string::npos,
           "translator keeps cubemap channels available");
    expect(translated.glsl_source.find("stscr_texture0(") != std::string::npos &&
               translated.glsl_source.find("texture(iChannel0") == std::string::npos,
           "translator rewrites 2D texture channel call");
    expect(translated.glsl_source.find("stscr_textureLod1(") != std::string::npos &&
               translated.glsl_source.find("textureLod(iChannel1") == std::string::npos,
           "translator rewrites cubemap textureLod channel call");
}

void test_unsupported_direct_channel_usage_fails_clearly() {
    const std::string source =
        "void mainImage(out vec4 fragColor, in vec2 fragCoord) {\n"
        "    fragColor = texelFetch(iChannel0, ivec2(fragCoord), 0);\n"
        "}\n";

    const auto translated = stscr::shader::translate_fragment_shader(source);
    expect(!translated.ok, "direct channel usage is rejected");
    expect(translated.error.find("unsupported direct iChannel usage") != std::string::npos,
           "direct channel usage has actionable error");
}

void test_forward_declarations_and_missing_common_helpers() {
    const std::string source =
        "float early(float value) { return late(value) + fbm(vec3(value)); }\n"
        "float late(float value) { return saturate(value); }\n"
        "void mainImage(out vec4 fragColor, in vec2 fragCoord) {\n"
        "    float d = line(fragCoord, vec2(0.0), vec2(1.0));\n"
        "    fragColor = vec4(early(d));\n"
        "}\n";

    const auto translated = stscr::shader::translate_fragment_shader(source);
    expect(translated.ok, "shader with forward calls and common helpers translates");
    expect(translated.glsl_source.find("float late(float value);") != std::string::npos,
           "translator emits function prototypes");
    expect(translated.glsl_source.find("float fbm(vec3 p)") != std::string::npos,
           "translator supplies missing fbm helper");
    expect(translated.glsl_source.find("float noise(vec3 p)") != std::string::npos,
           "translator supplies dependencies of missing fbm helper");
    expect(translated.glsl_source.find("float hash1(vec3 value)") != std::string::npos,
           "translator supplies dependencies of missing noise helper");
    expect(translated.glsl_source.find("float line(vec2 p, vec2 a, vec2 b)") != std::string::npos,
           "translator supplies missing line helper");
}

void test_struct_signatures_are_not_forward_declared_too_early() {
    const std::string source =
        "struct CameraInfo { vec3 origin; };\n"
        "#define INIT_CAMERA_INFO() CameraInfo(vec3(0.0))\n"
        "CameraInfo setup_camera(vec2 uv) { return CameraInfo(vec3(uv, 0.0)); }\n"
        "vec3 shade(CameraInfo camera) { return camera.origin; }\n"
        "void mainImage(out vec4 fragColor, in vec2 fragCoord) {\n"
        "    fragColor = vec4(shade(setup_camera(fragCoord)), 1.0);\n"
        "}\n";

    const auto translated = stscr::shader::translate_fragment_shader(source);
    expect(translated.ok, "shader with struct signatures translates");
    expect(translated.glsl_source.find("CameraInfo setup_camera(vec2 uv);") == std::string::npos,
           "translator does not predeclare functions that depend on user-defined structs");
}

void test_common_vector_truncations_are_made_explicit() {
    const std::string source =
        "vec3 source_vec3() {\n"
        "    return vec3(1.0, 2.0, 3.0);\n"
        "}\n"
        "vec2 returns_vec2() {\n"
        "    return source_vec3();\n"
        "}\n"
        "void mainImage(out vec4 fragColor, in vec2 fragCoord) {\n"
        "    vec3 p = vec3(fragCoord, 1.0);\n"
        "    vec2 a = p;\n"
        "    vec2 b;\n"
        "    b = source_vec3();\n"
        "    fragColor = vec4(a + b + returns_vec2(), 0.0, 1.0);\n"
        "}\n";

    const auto translated = stscr::shader::translate_fragment_shader(source);
    expect(translated.ok, "shader with implicit vector truncations translates");
    expect(translated.glsl_source.find("return vec2(source_vec3());") != std::string::npos,
           "translator normalizes vec3 return from vec2 function");
    expect(translated.glsl_source.find("vec2 a =vec2(p);") != std::string::npos ||
               translated.glsl_source.find("vec2 a = vec2(p);") != std::string::npos,
           "translator normalizes vec3 declaration into vec2 variable");
    expect(translated.glsl_source.find("b =vec2(source_vec3());") != std::string::npos ||
               translated.glsl_source.find("b = vec2(source_vec3());") != std::string::npos,
           "translator normalizes vec3 assignment into vec2 variable");
}

void test_package_round_trip() {
    const auto temp = std::filesystem::temp_directory_path() / "stscr_package_test_runtime.bin";
    const auto output = std::filesystem::temp_directory_path() / "stscr_package_test_output.scr";

    const std::vector<std::uint8_t> runtime = {'M', 'Z', 'f', 'a', 'k', 'e'};
    auto write_result = stscr::util::write_binary_file(temp, runtime);
    expect(write_result.ok, "fake runtime written");

    const stscr::package::ShaderPackage package{
        "translated shader",
        {stscr::package::FrameLimitMode::Fixed, 30},
    };
    const auto packaged = stscr::package::append_package_to_executable(temp, output, package);
    expect(packaged.ok, "package appended to executable");

    const auto read = stscr::package::read_package_from_executable(output);
    expect(read.ok, "package read from executable");
    expect(read.package.shader_source == package.shader_source, "shader source survives package round trip");
    expect(read.package.frame_limit.mode == stscr::package::FrameLimitMode::Fixed, "frame limit mode round trips");
    expect(read.package.frame_limit.target_fps == 30, "fixed FPS target round trips");

    std::filesystem::remove(temp);
    std::filesystem::remove(output);
}

}  // namespace

int main() {
    test_shader_translation();
    test_shader_with_channels();
    test_unsupported_direct_channel_usage_fails_clearly();
    test_forward_declarations_and_missing_common_helpers();
    test_struct_signatures_are_not_forward_declared_too_early();
    test_common_vector_truncations_are_made_explicit();
    test_package_round_trip();

    if (failures != 0) {
        std::cerr << failures << " test failure(s)\n";
        return 1;
    }

    std::cout << "all tests passed\n";
    return 0;
}
