#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "stscr/package/Package.h"
#include "stscr/shader/ShadertoyTranslator.h"

#include <windows.h>
#include <windowsx.h>
#include <GL/gl.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

namespace {

using GLchar = char;
using GLsizeiptr = std::ptrdiff_t;
using GlCreateShader = GLuint(APIENTRY*)(GLenum);
using GlShaderSource = void(APIENTRY*)(GLuint, GLsizei, const GLchar* const*, const GLint*);
using GlCompileShader = void(APIENTRY*)(GLuint);
using GlGetShaderiv = void(APIENTRY*)(GLuint, GLenum, GLint*);
using GlGetShaderInfoLog = void(APIENTRY*)(GLuint, GLsizei, GLsizei*, GLchar*);
using GlCreateProgram = GLuint(APIENTRY*)();
using GlAttachShader = void(APIENTRY*)(GLuint, GLuint);
using GlBindAttribLocation = void(APIENTRY*)(GLuint, GLuint, const GLchar*);
using GlLinkProgram = void(APIENTRY*)(GLuint);
using GlGetProgramiv = void(APIENTRY*)(GLuint, GLenum, GLint*);
using GlGetProgramInfoLog = void(APIENTRY*)(GLuint, GLsizei, GLsizei*, GLchar*);
using GlUseProgram = void(APIENTRY*)(GLuint);
using GlDeleteShader = void(APIENTRY*)(GLuint);
using GlDeleteProgram = void(APIENTRY*)(GLuint);
using GlGetUniformLocation = GLint(APIENTRY*)(GLuint, const GLchar*);
using GlUniform1f = void(APIENTRY*)(GLint, GLfloat);
using GlUniform1fv = void(APIENTRY*)(GLint, GLsizei, const GLfloat*);
using GlUniform1i = void(APIENTRY*)(GLint, GLint);
using GlUniform3f = void(APIENTRY*)(GLint, GLfloat, GLfloat, GLfloat);
using GlUniform3fv = void(APIENTRY*)(GLint, GLsizei, const GLfloat*);
using GlUniform4f = void(APIENTRY*)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
using GlActiveTexture = void(APIENTRY*)(GLenum);
using GlGenBuffers = void(APIENTRY*)(GLsizei, GLuint*);
using GlBindBuffer = void(APIENTRY*)(GLenum, GLuint);
using GlBufferData = void(APIENTRY*)(GLenum, GLsizeiptr, const void*, GLenum);
using GlDeleteBuffers = void(APIENTRY*)(GLsizei, const GLuint*);
using GlEnableVertexAttribArray = void(APIENTRY*)(GLuint);
using GlVertexAttribPointer = void(APIENTRY*)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
using GlGenVertexArrays = void(APIENTRY*)(GLsizei, GLuint*);
using GlBindVertexArray = void(APIENTRY*)(GLuint);
using GlDeleteVertexArrays = void(APIENTRY*)(GLsizei, const GLuint*);
using GlGenFramebuffers = void(APIENTRY*)(GLsizei, GLuint*);
using GlBindFramebuffer = void(APIENTRY*)(GLenum, GLuint);
using GlFramebufferTexture2D = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
using GlCheckFramebufferStatus = GLenum(APIENTRY*)(GLenum);
using GlDeleteFramebuffers = void(APIENTRY*)(GLsizei, const GLuint*);
using GlBlitFramebuffer = void(APIENTRY*)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
using WglSwapInterval = BOOL(WINAPI*)(int);

constexpr GLuint kPositionAttribute = 0;
constexpr GLenum kVertexShader = 0x8B31;
constexpr GLenum kFragmentShader = 0x8B30;
constexpr GLenum kCompileStatus = 0x8B81;
constexpr GLenum kLinkStatus = 0x8B82;
constexpr GLenum kInfoLogLength = 0x8B84;
constexpr GLenum kTexture0 = 0x84C0;
constexpr GLenum kArrayBuffer = 0x8892;
constexpr GLenum kStaticDraw = 0x88E4;
constexpr GLenum kClampToEdge = 0x812F;
constexpr GLenum kTextureCubeMap = 0x8513;
constexpr GLenum kTextureCubeMapPositiveX = 0x8515;
constexpr GLenum kFramebuffer = 0x8D40;
constexpr GLenum kReadFramebuffer = 0x8CA8;
constexpr GLenum kDrawFramebuffer = 0x8CA9;
constexpr GLenum kColorAttachment0 = 0x8CE0;
constexpr GLenum kFramebufferComplete = 0x8CD5;
constexpr GLenum kRgba8 = 0x8058;
constexpr float kSampleRate = 44100.0f;
constexpr int kMouseDismissDistance = 4;
constexpr UINT kWmDpiChanged = 0x02E0;

struct ScreenRect {
    int x = 0;
    int y = 0;
    int width = 1;
    int height = 1;
};

struct GlRect {
    GLint x = 0;
    GLint y = 0;
    GLsizei width = 0;
    GLsizei height = 0;
};

struct GlApi {
    GlCreateShader create_shader = nullptr;
    GlShaderSource shader_source = nullptr;
    GlCompileShader compile_shader = nullptr;
    GlGetShaderiv get_shader_iv = nullptr;
    GlGetShaderInfoLog get_shader_info_log = nullptr;
    GlCreateProgram create_program = nullptr;
    GlAttachShader attach_shader = nullptr;
    GlBindAttribLocation bind_attrib_location = nullptr;
    GlLinkProgram link_program = nullptr;
    GlGetProgramiv get_program_iv = nullptr;
    GlGetProgramInfoLog get_program_info_log = nullptr;
    GlUseProgram use_program = nullptr;
    GlDeleteShader delete_shader = nullptr;
    GlDeleteProgram delete_program = nullptr;
    GlGetUniformLocation get_uniform_location = nullptr;
    GlUniform1f uniform_1f = nullptr;
    GlUniform1fv uniform_1fv = nullptr;
    GlUniform1i uniform_1i = nullptr;
    GlUniform3f uniform_3f = nullptr;
    GlUniform3fv uniform_3fv = nullptr;
    GlUniform4f uniform_4f = nullptr;
    GlActiveTexture active_texture = nullptr;
    GlGenBuffers gen_buffers = nullptr;
    GlBindBuffer bind_buffer = nullptr;
    GlBufferData buffer_data = nullptr;
    GlDeleteBuffers delete_buffers = nullptr;
    GlEnableVertexAttribArray enable_vertex_attrib_array = nullptr;
    GlVertexAttribPointer vertex_attrib_pointer = nullptr;
    GlGenVertexArrays gen_vertex_arrays = nullptr;
    GlBindVertexArray bind_vertex_array = nullptr;
    GlDeleteVertexArrays delete_vertex_arrays = nullptr;
    GlGenFramebuffers gen_framebuffers = nullptr;
    GlBindFramebuffer bind_framebuffer = nullptr;
    GlFramebufferTexture2D framebuffer_texture_2d = nullptr;
    GlCheckFramebufferStatus check_framebuffer_status = nullptr;
    GlDeleteFramebuffers delete_framebuffers = nullptr;
    GlBlitFramebuffer blit_framebuffer = nullptr;
    WglSwapInterval swap_interval = nullptr;
};

struct GlProgram {
    GLuint id = 0;
    GLint resolution_location = -1;
    GLint time_location = -1;
    GLint time_delta_location = -1;
    GLint frame_location = -1;
    GLint mouse_location = -1;
    GLint date_location = -1;
    GLint sample_rate_location = -1;
    GLint channel_time_location = -1;
    GLint channel_resolution_location = -1;
    GLint channel_2d_locations[4] = {-1, -1, -1, -1};
    GLint channel_cube_locations[4] = {-1, -1, -1, -1};
};

struct FullscreenGeometry {
    GLuint vertex_array = 0;
    GLuint vertex_buffer = 0;
    bool uses_vertex_array = false;
};

struct AppState {
    HWND window = nullptr;
    HDC device_context = nullptr;
    HGLRC gl_context = nullptr;
    GlApi gl;
    GlProgram program;
    FullscreenGeometry geometry;
    GLuint fallback_2d_texture = 0;
    GLuint fallback_cube_texture = 0;
    std::chrono::steady_clock::time_point start_time;
    std::chrono::steady_clock::time_point previous_frame_time;
    std::chrono::steady_clock::time_point next_frame_time;
    stscr::package::FrameLimit frame_limit;
    std::uint32_t sleep_limit_fps = 0;
    GLsizei viewport_width = 1;
    GLsizei viewport_height = 1;
    bool viewport_dirty = true;
    std::vector<GlRect> monitor_scissor_rects;
    float render_scale = 1.0f;
    GLuint render_fbo = 0;
    GLuint render_texture = 0;
    GLsizei render_width = 1;
    GLsizei render_height = 1;
    std::vector<GlRect> render_scissor_rects;
    std::time_t cached_date_time = 0;
    GLfloat cached_date[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    float mouse_click_x = 0.0f;
    float mouse_click_y = 0.0f;
    POINT initial_mouse_position{};
    bool has_initial_mouse_position = false;
    int frame = 0;
    bool running = true;
};

AppState g_app;

template <typename T>
bool load_gl_function(T& target, const char* name) {
    const PROC proc = wglGetProcAddress(name);
    if (proc == nullptr || proc == reinterpret_cast<PROC>(1) || proc == reinterpret_cast<PROC>(2) ||
        proc == reinterpret_cast<PROC>(3) || proc == reinterpret_cast<PROC>(-1)) {
        target = nullptr;
        return false;
    }

    static_assert(sizeof(target) == sizeof(proc), "OpenGL function pointer size mismatch");
    std::memcpy(&target, &proc, sizeof(target));
    return true;
}

void set_uniform_1f(const GlApi& gl, GLint location, GLfloat value) {
    if (location >= 0) {
        gl.uniform_1f(location, value);
    }
}

void set_uniform_1i(const GlApi& gl, GLint location, GLint value) {
    if (location >= 0) {
        gl.uniform_1i(location, value);
    }
}

void set_uniform_1fv(const GlApi& gl, GLint location, GLsizei count, const GLfloat* values) {
    if (location >= 0) {
        gl.uniform_1fv(location, count, values);
    }
}

void set_uniform_3f(const GlApi& gl, GLint location, GLfloat x, GLfloat y, GLfloat z) {
    if (location >= 0) {
        gl.uniform_3f(location, x, y, z);
    }
}

void set_uniform_3fv(const GlApi& gl, GLint location, GLsizei count, const GLfloat* values) {
    if (location >= 0) {
        gl.uniform_3fv(location, count, values);
    }
}

void set_uniform_4f(const GlApi& gl, GLint location, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
    if (location >= 0) {
        gl.uniform_4f(location, x, y, z, w);
    }
}

template <typename T>
void load_optional_gl_function(T& target, const char* name) {
    load_gl_function(target, name);
}

bool load_gl_api(GlApi& gl, std::string& error) {
    if (!load_gl_function(gl.create_shader, "glCreateShader") ||
        !load_gl_function(gl.shader_source, "glShaderSource") ||
        !load_gl_function(gl.compile_shader, "glCompileShader") ||
        !load_gl_function(gl.get_shader_iv, "glGetShaderiv") ||
        !load_gl_function(gl.get_shader_info_log, "glGetShaderInfoLog") ||
        !load_gl_function(gl.create_program, "glCreateProgram") ||
        !load_gl_function(gl.attach_shader, "glAttachShader") ||
        !load_gl_function(gl.bind_attrib_location, "glBindAttribLocation") ||
        !load_gl_function(gl.link_program, "glLinkProgram") ||
        !load_gl_function(gl.get_program_iv, "glGetProgramiv") ||
        !load_gl_function(gl.get_program_info_log, "glGetProgramInfoLog") ||
        !load_gl_function(gl.use_program, "glUseProgram") ||
        !load_gl_function(gl.delete_shader, "glDeleteShader") ||
        !load_gl_function(gl.delete_program, "glDeleteProgram") ||
        !load_gl_function(gl.get_uniform_location, "glGetUniformLocation") ||
        !load_gl_function(gl.uniform_1f, "glUniform1f") ||
        !load_gl_function(gl.uniform_1fv, "glUniform1fv") ||
        !load_gl_function(gl.uniform_1i, "glUniform1i") ||
        !load_gl_function(gl.uniform_3f, "glUniform3f") ||
        !load_gl_function(gl.uniform_3fv, "glUniform3fv") ||
        !load_gl_function(gl.uniform_4f, "glUniform4f") ||
        !load_gl_function(gl.active_texture, "glActiveTexture") ||
        !load_gl_function(gl.gen_buffers, "glGenBuffers") ||
        !load_gl_function(gl.bind_buffer, "glBindBuffer") ||
        !load_gl_function(gl.buffer_data, "glBufferData") ||
        !load_gl_function(gl.delete_buffers, "glDeleteBuffers") ||
        !load_gl_function(gl.enable_vertex_attrib_array, "glEnableVertexAttribArray") ||
        !load_gl_function(gl.vertex_attrib_pointer, "glVertexAttribPointer")) {
        error = "failed to load required OpenGL functions";
        return false;
    }
    load_optional_gl_function(gl.swap_interval, "wglSwapIntervalEXT");
    load_optional_gl_function(gl.gen_vertex_arrays, "glGenVertexArrays");
    load_optional_gl_function(gl.bind_vertex_array, "glBindVertexArray");
    load_optional_gl_function(gl.delete_vertex_arrays, "glDeleteVertexArrays");
    load_optional_gl_function(gl.gen_framebuffers, "glGenFramebuffers");
    load_optional_gl_function(gl.bind_framebuffer, "glBindFramebuffer");
    load_optional_gl_function(gl.framebuffer_texture_2d, "glFramebufferTexture2D");
    load_optional_gl_function(gl.check_framebuffer_status, "glCheckFramebufferStatus");
    load_optional_gl_function(gl.delete_framebuffers, "glDeleteFramebuffers");
    load_optional_gl_function(gl.blit_framebuffer, "glBlitFramebuffer");
    return true;
}

bool supports_framebuffers(const GlApi& gl) {
    return gl.gen_framebuffers != nullptr && gl.bind_framebuffer != nullptr &&
           gl.framebuffer_texture_2d != nullptr && gl.check_framebuffer_status != nullptr &&
           gl.delete_framebuffers != nullptr && gl.blit_framebuffer != nullptr;
}

std::string get_shader_log(const GlApi& gl, GLuint shader) {
    GLint length = 0;
    gl.get_shader_iv(shader, kInfoLogLength, &length);
    std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
    GLsizei written = 0;
    gl.get_shader_info_log(shader, length, &written, log.data());
    log.resize(static_cast<std::size_t>(written));
    return log;
}

std::string get_program_log(const GlApi& gl, GLuint program) {
    GLint length = 0;
    gl.get_program_iv(program, kInfoLogLength, &length);
    std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
    GLsizei written = 0;
    gl.get_program_info_log(program, length, &written, log.data());
    log.resize(static_cast<std::size_t>(written));
    return log;
}

bool compile_shader(const GlApi& gl, GLenum type, const std::string& source, GLuint& shader, std::string& error) {
    shader = gl.create_shader(type);
    const GLchar* source_ptr = source.c_str();
    gl.shader_source(shader, 1, &source_ptr, nullptr);
    gl.compile_shader(shader);

    GLint status = 0;
    gl.get_shader_iv(shader, kCompileStatus, &status);
    if (status == GL_TRUE) {
        return true;
    }

    error = get_shader_log(gl, shader);
    gl.delete_shader(shader);
    shader = 0;
    return false;
}

bool create_program(const GlApi& gl, const std::string& fragment_source, GlProgram& program, std::string& error) {
    const std::string vertex_source =
        "#version 130\n"
        "in vec2 stscr_Position;\n"
        "void main() {\n"
        "    gl_Position = vec4(stscr_Position, 0.0, 1.0);\n"
        "}\n";

    GLuint vertex_shader = 0;
    GLuint fragment_shader = 0;
    if (!compile_shader(gl, kVertexShader, vertex_source, vertex_shader, error)) {
        error = "vertex shader compilation failed: " + error;
        return false;
    }
    if (!compile_shader(gl, kFragmentShader, fragment_source, fragment_shader, error)) {
        gl.delete_shader(vertex_shader);
        error = "fragment shader compilation failed: " + error;
        return false;
    }

    program.id = gl.create_program();
    gl.attach_shader(program.id, vertex_shader);
    gl.attach_shader(program.id, fragment_shader);
    gl.bind_attrib_location(program.id, kPositionAttribute, "stscr_Position");
    gl.link_program(program.id);
    gl.delete_shader(vertex_shader);
    gl.delete_shader(fragment_shader);

    GLint status = 0;
    gl.get_program_iv(program.id, kLinkStatus, &status);
    if (status != GL_TRUE) {
        error = "program link failed: " + get_program_log(gl, program.id);
        gl.delete_program(program.id);
        program.id = 0;
        return false;
    }

    program.resolution_location = gl.get_uniform_location(program.id, "iResolution");
    program.time_location = gl.get_uniform_location(program.id, "iTime");
    program.time_delta_location = gl.get_uniform_location(program.id, "iTimeDelta");
    program.frame_location = gl.get_uniform_location(program.id, "iFrame");
    program.mouse_location = gl.get_uniform_location(program.id, "iMouse");
    program.date_location = gl.get_uniform_location(program.id, "iDate");
    program.sample_rate_location = gl.get_uniform_location(program.id, "iSampleRate");
    program.channel_time_location = gl.get_uniform_location(program.id, "iChannelTime");
    program.channel_resolution_location = gl.get_uniform_location(program.id, "iChannelResolution");
    program.channel_2d_locations[0] = gl.get_uniform_location(program.id, "stscr_iChannel2D0");
    program.channel_2d_locations[1] = gl.get_uniform_location(program.id, "stscr_iChannel2D1");
    program.channel_2d_locations[2] = gl.get_uniform_location(program.id, "stscr_iChannel2D2");
    program.channel_2d_locations[3] = gl.get_uniform_location(program.id, "stscr_iChannel2D3");
    program.channel_cube_locations[0] = gl.get_uniform_location(program.id, "stscr_iChannelCube0");
    program.channel_cube_locations[1] = gl.get_uniform_location(program.id, "stscr_iChannelCube1");
    program.channel_cube_locations[2] = gl.get_uniform_location(program.id, "stscr_iChannelCube2");
    program.channel_cube_locations[3] = gl.get_uniform_location(program.id, "stscr_iChannelCube3");
    return true;
}

bool supports_vertex_arrays(const GlApi& gl) {
    return gl.gen_vertex_arrays != nullptr && gl.bind_vertex_array != nullptr && gl.delete_vertex_arrays != nullptr;
}

bool create_fullscreen_geometry(const GlApi& gl, FullscreenGeometry& geometry, std::string& error) {
    constexpr GLfloat vertices[] = {
        -1.0f, -1.0f,
        3.0f, -1.0f,
        -1.0f, 3.0f,
    };

    if (supports_vertex_arrays(gl)) {
        gl.gen_vertex_arrays(1, &geometry.vertex_array);
        geometry.uses_vertex_array = geometry.vertex_array != 0;
        if (geometry.uses_vertex_array) {
            gl.bind_vertex_array(geometry.vertex_array);
        }
    }

    gl.gen_buffers(1, &geometry.vertex_buffer);
    if (geometry.vertex_buffer == 0) {
        error = "failed to create fullscreen vertex buffer";
        return false;
    }

    gl.bind_buffer(kArrayBuffer, geometry.vertex_buffer);
    gl.buffer_data(kArrayBuffer, sizeof(vertices), vertices, kStaticDraw);
    gl.enable_vertex_attrib_array(kPositionAttribute);
    gl.vertex_attrib_pointer(kPositionAttribute, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), nullptr);

    if (geometry.uses_vertex_array) {
        gl.bind_vertex_array(0);
    }
    gl.bind_buffer(kArrayBuffer, 0);
    return true;
}

void bind_fullscreen_geometry(const GlApi& gl, const FullscreenGeometry& geometry) {
    if (geometry.uses_vertex_array) {
        gl.bind_vertex_array(geometry.vertex_array);
        return;
    }

    gl.bind_buffer(kArrayBuffer, geometry.vertex_buffer);
    gl.enable_vertex_attrib_array(kPositionAttribute);
    gl.vertex_attrib_pointer(kPositionAttribute, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), nullptr);
}

void delete_fullscreen_geometry(const GlApi& gl, FullscreenGeometry& geometry) {
    if (geometry.vertex_buffer != 0 && gl.delete_buffers != nullptr) {
        gl.delete_buffers(1, &geometry.vertex_buffer);
        geometry.vertex_buffer = 0;
    }
    if (geometry.vertex_array != 0 && gl.delete_vertex_arrays != nullptr) {
        gl.delete_vertex_arrays(1, &geometry.vertex_array);
        geometry.vertex_array = 0;
    }
    geometry.uses_vertex_array = false;
}

std::filesystem::path current_executable_path() {
    std::vector<wchar_t> buffer(MAX_PATH);
    while (true) {
        const DWORD size = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (size == 0) {
            return {};
        }
        if (size < buffer.size()) {
            return std::filesystem::path(std::wstring(buffer.data(), size));
        }
        buffer.resize(buffer.size() * 2);
    }
}

stscr::package::ShaderPackage load_embedded_or_default_package() {
    const auto package = stscr::package::read_package_from_executable(current_executable_path());
    if (package.ok) {
        return package.package;
    }

    const auto translated = stscr::shader::translate_fragment_shader(stscr::package::default_shader_source());
    if (translated.ok) {
        return {translated.glsl_source, {}};
    }
    return {};
}

void show_error(const std::string& message) {
    MessageBoxA(nullptr, message.c_str(), "shadertoy-to-scr", MB_OK | MB_ICONERROR);
}

bool create_gl_context(HWND window, HDC& device_context, HGLRC& gl_context, std::string& error) {
    device_context = GetDC(window);
    if (device_context == nullptr) {
        error = "failed to acquire window device context";
        return false;
    }

    PIXELFORMATDESCRIPTOR descriptor{};
    descriptor.nSize = sizeof(descriptor);
    descriptor.nVersion = 1;
    descriptor.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    descriptor.iPixelType = PFD_TYPE_RGBA;
    descriptor.cColorBits = 32;
    descriptor.cDepthBits = 0;
    descriptor.iLayerType = PFD_MAIN_PLANE;

    const int pixel_format = ChoosePixelFormat(device_context, &descriptor);
    if (pixel_format == 0 || SetPixelFormat(device_context, pixel_format, &descriptor) == FALSE) {
        error = "failed to configure an OpenGL pixel format";
        return false;
    }

    gl_context = wglCreateContext(device_context);
    if (gl_context == nullptr || wglMakeCurrent(device_context, gl_context) == FALSE) {
        error = "failed to create OpenGL context";
        return false;
    }

    return true;
}

GLuint create_fallback_texture() {
    GLuint texture = 0;
    const unsigned char pixel[4] = {0, 0, 0, 255};
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kClampToEdge);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kClampToEdge);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    return texture;
}

GLuint create_fallback_cube_texture() {
    GLuint texture = 0;
    const unsigned char pixel[4] = {0, 0, 0, 255};
    glGenTextures(1, &texture);
    glBindTexture(kTextureCubeMap, texture);
    glTexParameteri(kTextureCubeMap, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(kTextureCubeMap, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(kTextureCubeMap, GL_TEXTURE_WRAP_S, kClampToEdge);
    glTexParameteri(kTextureCubeMap, GL_TEXTURE_WRAP_T, kClampToEdge);
    for (int face = 0; face < 6; ++face) {
        glTexImage2D(
            static_cast<GLenum>(kTextureCubeMapPositiveX + face),
            0,
            GL_RGBA,
            1,
            1,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            pixel);
    }
    return texture;
}

void bind_channel_textures(const AppState& app) {
    for (int channel = 0; channel < 4; ++channel) {
        const int texture_2d_unit = channel;
        const int texture_cube_unit = channel + 4;

        app.gl.active_texture(static_cast<GLenum>(kTexture0 + texture_2d_unit));
        glBindTexture(GL_TEXTURE_2D, app.fallback_2d_texture);
        set_uniform_1i(app.gl, app.program.channel_2d_locations[channel], texture_2d_unit);

        app.gl.active_texture(static_cast<GLenum>(kTexture0 + texture_cube_unit));
        glBindTexture(kTextureCubeMap, app.fallback_cube_texture);
        set_uniform_1i(app.gl, app.program.channel_cube_locations[channel], texture_cube_unit);
    }
}

void initialize_static_uniforms(const AppState& app) {
    const GLfloat channel_resolutions[12] = {
        1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
        1.0f, 1.0f, 1.0f,
    };

    app.gl.use_program(app.program.id);
    set_uniform_1f(app.gl, app.program.sample_rate_location, kSampleRate);
    set_uniform_3fv(app.gl, app.program.channel_resolution_location, 4, channel_resolutions);
    bind_channel_textures(app);
}

template <typename T>
bool load_module_function(HMODULE module, const char* name, T& target) {
    if (module == nullptr) {
        target = nullptr;
        return false;
    }
    const FARPROC proc = GetProcAddress(module, name);
    if (proc == nullptr) {
        target = nullptr;
        return false;
    }
    static_assert(sizeof(target) == sizeof(proc), "Function pointer size mismatch");
    std::memcpy(&target, &proc, sizeof(target));
    return true;
}

void enable_dpi_awareness() {
    const HMODULE user32 = GetModuleHandleW(L"user32.dll");
    using SetDpiContextFn = BOOL(WINAPI*)(HANDLE);
    SetDpiContextFn set_dpi_context = nullptr;
    if (load_module_function(user32, "SetProcessDpiAwarenessContext", set_dpi_context)) {
        const auto per_monitor_v2 = reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(-4));
        const auto per_monitor_v1 = reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(-3));
        if (set_dpi_context(per_monitor_v2) != FALSE || set_dpi_context(per_monitor_v1) != FALSE) {
            return;
        }
    }

    using SetDpiAwareFn = BOOL(WINAPI*)();
    SetDpiAwareFn set_dpi_aware = nullptr;
    if (load_module_function(user32, "SetProcessDPIAware", set_dpi_aware)) {
        set_dpi_aware();
    }
}

ScreenRect virtual_screen_bounds() {
    const int virtual_width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int virtual_height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (virtual_width > 0 && virtual_height > 0) {
        return {
            GetSystemMetrics(SM_XVIRTUALSCREEN),
            GetSystemMetrics(SM_YVIRTUALSCREEN),
            virtual_width,
            virtual_height,
        };
    }

    return {
        0,
        0,
        std::max(1, GetSystemMetrics(SM_CXSCREEN)),
        std::max(1, GetSystemMetrics(SM_CYSCREEN)),
    };
}

struct MonitorScissorContext {
    POINT client_origin{};
    GLsizei viewport_width = 1;
    GLsizei viewport_height = 1;
    std::vector<GlRect>* rects = nullptr;
};

BOOL CALLBACK collect_monitor_scissor_rect(HMONITOR monitor, HDC, LPRECT, LPARAM user_data) {
    auto* context = reinterpret_cast<MonitorScissorContext*>(user_data);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info) == FALSE) {
        return TRUE;
    }

    const long left = std::max<long>(0, info.rcMonitor.left - context->client_origin.x);
    const long top = std::max<long>(0, info.rcMonitor.top - context->client_origin.y);
    const long right = std::min<long>(context->viewport_width, info.rcMonitor.right - context->client_origin.x);
    const long bottom = std::min<long>(context->viewport_height, info.rcMonitor.bottom - context->client_origin.y);
    if (right <= left || bottom <= top) {
        return TRUE;
    }

    context->rects->push_back({
        static_cast<GLint>(left),
        static_cast<GLint>(context->viewport_height - bottom),
        static_cast<GLsizei>(right - left),
        static_cast<GLsizei>(bottom - top),
    });
    return TRUE;
}

void update_monitor_scissor_rects(AppState& app) {
    app.monitor_scissor_rects.clear();
    if (app.window == nullptr) {
        return;
    }

    POINT client_origin{0, 0};
    if (ClientToScreen(app.window, &client_origin) == FALSE) {
        return;
    }

    MonitorScissorContext context{
        client_origin,
        app.viewport_width,
        app.viewport_height,
        &app.monitor_scissor_rects,
    };
    EnumDisplayMonitors(nullptr, nullptr, collect_monitor_scissor_rect, reinterpret_cast<LPARAM>(&context));

    if (app.monitor_scissor_rects.size() == 1) {
        const GlRect& only = app.monitor_scissor_rects.front();
        if (only.x == 0 && only.y == 0 && only.width == app.viewport_width && only.height == app.viewport_height) {
            app.monitor_scissor_rects.clear();
        }
    }
}

void destroy_render_target(AppState& app) {
    if (app.render_fbo != 0 && app.gl.delete_framebuffers != nullptr) {
        app.gl.delete_framebuffers(1, &app.render_fbo);
        app.render_fbo = 0;
    }
    if (app.render_texture != 0) {
        glDeleteTextures(1, &app.render_texture);
        app.render_texture = 0;
    }
    app.render_scissor_rects.clear();
}

void update_render_target(AppState& app) {
    destroy_render_target(app);
    app.render_width = app.viewport_width;
    app.render_height = app.viewport_height;

    if (app.render_scale >= 0.999f || !supports_framebuffers(app.gl)) {
        return;
    }

    const GLsizei target_width =
        std::max<GLsizei>(1, static_cast<GLsizei>(std::lround(static_cast<double>(app.viewport_width) * app.render_scale)));
    const GLsizei target_height =
        std::max<GLsizei>(1, static_cast<GLsizei>(std::lround(static_cast<double>(app.viewport_height) * app.render_scale)));

    glGenTextures(1, &app.render_texture);
    if (app.render_texture == 0) {
        return;
    }
    glBindTexture(GL_TEXTURE_2D, app.render_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, kClampToEdge);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, kClampToEdge);
    glTexImage2D(GL_TEXTURE_2D, 0, kRgba8, target_width, target_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindTexture(GL_TEXTURE_2D, 0);

    app.gl.gen_framebuffers(1, &app.render_fbo);
    if (app.render_fbo == 0) {
        destroy_render_target(app);
        return;
    }
    app.gl.bind_framebuffer(kFramebuffer, app.render_fbo);
    app.gl.framebuffer_texture_2d(kFramebuffer, kColorAttachment0, GL_TEXTURE_2D, app.render_texture, 0);
    const GLenum status = app.gl.check_framebuffer_status(kFramebuffer);
    if (status != kFramebufferComplete) {
        app.gl.bind_framebuffer(kFramebuffer, 0);
        destroy_render_target(app);
        return;
    }
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    app.gl.bind_framebuffer(kFramebuffer, 0);

    app.render_width = target_width;
    app.render_height = target_height;

    if (!app.monitor_scissor_rects.empty()) {
        const double scale_x = static_cast<double>(app.render_width) / static_cast<double>(app.viewport_width);
        const double scale_y = static_cast<double>(app.render_height) / static_cast<double>(app.viewport_height);
        app.render_scissor_rects.reserve(app.monitor_scissor_rects.size());
        for (const GlRect& rect : app.monitor_scissor_rects) {
            const auto left = std::max<GLint>(0, static_cast<GLint>(std::floor(rect.x * scale_x)) - 1);
            const auto bottom = std::max<GLint>(0, static_cast<GLint>(std::floor(rect.y * scale_y)) - 1);
            const auto right =
                std::min<GLint>(app.render_width, static_cast<GLint>(std::ceil((rect.x + rect.width) * scale_x)) + 1);
            const auto top =
                std::min<GLint>(app.render_height, static_cast<GLint>(std::ceil((rect.y + rect.height) * scale_y)) + 1);
            if (right > left && top > bottom) {
                app.render_scissor_rects.push_back({
                    left,
                    bottom,
                    static_cast<GLsizei>(right - left),
                    static_cast<GLsizei>(top - bottom),
                });
            }
        }
    }
}

BOOL CALLBACK collect_max_refresh_rate(HMONITOR monitor, HDC, LPRECT, LPARAM user_data) {
    auto* max_refresh = reinterpret_cast<std::uint32_t*>(user_data);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info) == FALSE) {
        return TRUE;
    }

    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    if (EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) == FALSE) {
        return TRUE;
    }

    if (mode.dmDisplayFrequency > 1 && mode.dmDisplayFrequency <= 1000) {
        *max_refresh = std::max(*max_refresh, static_cast<std::uint32_t>(mode.dmDisplayFrequency));
    }
    return TRUE;
}

std::uint32_t display_refresh_rate(HDC device_context) {
    std::uint32_t max_refresh = 0;
    EnumDisplayMonitors(nullptr, nullptr, collect_max_refresh_rate, reinterpret_cast<LPARAM>(&max_refresh));
    if (max_refresh > 1) {
        return max_refresh;
    }

    const int refresh = GetDeviceCaps(device_context, VREFRESH);
    if (refresh > 1 && refresh <= 1000) {
        return static_cast<std::uint32_t>(refresh);
    }
    return 60;
}

bool set_swap_interval(const GlApi& gl, int interval) {
    return gl.swap_interval != nullptr && gl.swap_interval(interval) == TRUE;
}

void apply_frame_limit(AppState& app) {
    app.sleep_limit_fps = 0;

    if (app.frame_limit.mode == stscr::package::FrameLimitMode::Unlocked) {
        set_swap_interval(app.gl, 0);
        return;
    }

    if (app.frame_limit.mode == stscr::package::FrameLimitMode::Fixed) {
        set_swap_interval(app.gl, 0);
        app.sleep_limit_fps = app.frame_limit.target_fps;
        return;
    }

    set_swap_interval(app.gl, 1);
    app.sleep_limit_fps = display_refresh_rate(app.device_context);
}

std::tm local_time() {
    std::tm output{};
    const std::time_t now = std::time(nullptr);
#if defined(_WIN32)
    localtime_s(&output, &now);
#else
    localtime_r(&now, &output);
#endif
    return output;
}

void update_cached_date(AppState& app) {
    const std::time_t now = std::time(nullptr);
    if (now == app.cached_date_time) {
        return;
    }

    app.cached_date_time = now;
    const auto time_info = local_time();
    app.cached_date[0] = static_cast<float>(time_info.tm_year + 1900);
    app.cached_date[1] = static_cast<float>(time_info.tm_mon + 1);
    app.cached_date[2] = static_cast<float>(time_info.tm_mday);
    app.cached_date[3] = static_cast<float>(time_info.tm_hour * 3600 + time_info.tm_min * 60 + time_info.tm_sec);
}

void update_shadertoy_uniforms(AppState& app) {
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = std::chrono::duration<float>(now - app.start_time).count();
    const auto delta = std::chrono::duration<float>(now - app.previous_frame_time).count();
    app.previous_frame_time = now;
    update_cached_date(app);

    const GLfloat channel_times[4] = {elapsed, elapsed, elapsed, elapsed};
    const float scale_x = static_cast<float>(app.render_width) / static_cast<float>(app.viewport_width);
    const float scale_y = static_cast<float>(app.render_height) / static_cast<float>(app.viewport_height);
    const auto flip_y = [&app, scale_y](float y) {
        return static_cast<float>(app.render_height) - y * scale_y;
    };
    const auto flip_signed_y = [flip_y](float y) {
        const float sign = y < 0.0f ? -1.0f : 1.0f;
        return sign * flip_y(std::abs(y));
    };

    set_uniform_3f(app.gl,
                   app.program.resolution_location,
                   static_cast<float>(app.render_width),
                   static_cast<float>(app.render_height),
                   1.0f);
    set_uniform_1f(app.gl, app.program.time_location, elapsed);
    set_uniform_1f(app.gl, app.program.time_delta_location, delta);
    set_uniform_1i(app.gl, app.program.frame_location, app.frame++);
    set_uniform_4f(app.gl,
                   app.program.mouse_location,
                   app.mouse_x * scale_x,
                   flip_y(app.mouse_y),
                   app.mouse_click_x * scale_x,
                   flip_signed_y(app.mouse_click_y));
    set_uniform_4f(app.gl,
                   app.program.date_location,
                   app.cached_date[0],
                   app.cached_date[1],
                   app.cached_date[2],
                   app.cached_date[3]);
    set_uniform_1fv(app.gl, app.program.channel_time_location, 4, channel_times);
}

void update_viewport_from_window(AppState& app) {
    RECT rect{};
    GetClientRect(app.window, &rect);
    app.viewport_width = std::max<GLsizei>(1, static_cast<GLsizei>(rect.right - rect.left));
    app.viewport_height = std::max<GLsizei>(1, static_cast<GLsizei>(rect.bottom - rect.top));
    app.viewport_dirty = true;
}

void close_screensaver(HWND window) {
    g_app.running = false;
    DestroyWindow(window);
}

void update_mouse_position_from_message(AppState& app, LPARAM l_param) {
    app.mouse_x = static_cast<float>(GET_X_LPARAM(l_param));
    app.mouse_y = static_cast<float>(GET_Y_LPARAM(l_param));
}

void record_initial_mouse_position(HWND window, AppState& app) {
    POINT cursor{};
    if (GetCursorPos(&cursor) != FALSE) {
        ScreenToClient(window, &cursor);
    }
    app.initial_mouse_position = cursor;
    app.mouse_x = static_cast<float>(cursor.x);
    app.mouse_y = static_cast<float>(cursor.y);
    app.has_initial_mouse_position = true;
}

bool should_dismiss_for_mouse_move(HWND window, AppState& app, LPARAM l_param) {
    if (!app.has_initial_mouse_position) {
        record_initial_mouse_position(window, app);
        return false;
    }

    const int x = GET_X_LPARAM(l_param);
    const int y = GET_Y_LPARAM(l_param);
    return std::abs(x - app.initial_mouse_position.x) > kMouseDismissDistance ||
           std::abs(y - app.initial_mouse_position.y) > kMouseDismissDistance;
}

void draw_fullscreen_scissored(const std::vector<GlRect>& scissor_rects) {
    if (scissor_rects.empty()) {
        glDrawArrays(GL_TRIANGLES, 0, 3);
        return;
    }

    glEnable(GL_SCISSOR_TEST);
    for (const GlRect& rect : scissor_rects) {
        glScissor(rect.x, rect.y, rect.width, rect.height);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glDisable(GL_SCISSOR_TEST);
}

void render_frame(AppState& app) {
    if (app.viewport_dirty) {
        update_monitor_scissor_rects(app);
        update_render_target(app);
        app.viewport_dirty = false;
    }

    app.gl.use_program(app.program.id);
    update_shadertoy_uniforms(app);
    bind_fullscreen_geometry(app.gl, app.geometry);

    if (app.render_fbo != 0) {
        app.gl.bind_framebuffer(kFramebuffer, app.render_fbo);
        glViewport(0, 0, app.render_width, app.render_height);
        draw_fullscreen_scissored(app.render_scissor_rects);

        app.gl.bind_framebuffer(kReadFramebuffer, app.render_fbo);
        app.gl.bind_framebuffer(kDrawFramebuffer, 0);
        app.gl.blit_framebuffer(0, 0, app.render_width, app.render_height, 0, 0,
                                app.viewport_width, app.viewport_height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        app.gl.bind_framebuffer(kFramebuffer, 0);
    } else {
        glViewport(0, 0, app.viewport_width, app.viewport_height);
        draw_fullscreen_scissored(app.monitor_scissor_rects);
    }
    SwapBuffers(app.device_context);

    if (app.sleep_limit_fps != 0) {
        const auto frame_duration = std::chrono::duration<double>(1.0 / app.sleep_limit_fps);
        app.next_frame_time += std::chrono::duration_cast<std::chrono::steady_clock::duration>(frame_duration);
        const auto now = std::chrono::steady_clock::now();
        if (app.next_frame_time > now) {
            Sleep(static_cast<DWORD>(
                std::chrono::duration_cast<std::chrono::milliseconds>(app.next_frame_time - now).count()));
        } else {
            app.next_frame_time = now;
        }
    }
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    switch (message) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            close_screensaver(window);
            return 0;
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_MOUSEWHEEL:
            close_screensaver(window);
            return 0;
        case WM_MOUSEMOVE:
            update_mouse_position_from_message(g_app, l_param);
            if (should_dismiss_for_mouse_move(window, g_app, l_param)) {
                close_screensaver(window);
            }
            return 0;
        case WM_SIZE:
            g_app.viewport_width = std::max<GLsizei>(1, static_cast<GLsizei>(LOWORD(l_param)));
            g_app.viewport_height = std::max<GLsizei>(1, static_cast<GLsizei>(HIWORD(l_param)));
            g_app.viewport_dirty = true;
            return 0;
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(l_param);
            const ScreenRect bounds = virtual_screen_bounds();
            info->ptMaxSize.x = std::max(info->ptMaxSize.x, static_cast<LONG>(bounds.width));
            info->ptMaxSize.y = std::max(info->ptMaxSize.y, static_cast<LONG>(bounds.height));
            info->ptMaxTrackSize.x = std::max(info->ptMaxTrackSize.x, static_cast<LONG>(bounds.width));
            info->ptMaxTrackSize.y = std::max(info->ptMaxTrackSize.y, static_cast<LONG>(bounds.height));
            return 0;
        }
        case kWmDpiChanged:
            return 0;
        case WM_DISPLAYCHANGE: {
            const ScreenRect bounds = virtual_screen_bounds();
            SetWindowPos(
                window,
                HWND_TOPMOST,
                bounds.x,
                bounds.y,
                bounds.width,
                bounds.height,
                SWP_NOOWNERZORDER | SWP_NOACTIVATE);
            record_initial_mouse_position(window, g_app);
            if (g_app.window != nullptr) {
                update_viewport_from_window(g_app);
            }
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(l_param) == HTCLIENT) {
                SetCursor(nullptr);
                return TRUE;
            }
            return DefWindowProcW(window, message, w_param, l_param);
        case WM_LBUTTONUP:
            update_mouse_position_from_message(g_app, l_param);
            return 0;
        case WM_CLOSE:
            close_screensaver(window);
            return 0;
        case WM_DESTROY:
            g_app.running = false;
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(window, message, w_param, l_param);
    }
}

bool create_saver_window(HINSTANCE instance, HWND& window, std::string& error) {
    const wchar_t* class_name = L"stscr_screensaver_window";
    WNDCLASSW window_class{};
    window_class.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = class_name;
    window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);

    if (RegisterClassW(&window_class) == 0) {
        error = "failed to register screensaver window class";
        return false;
    }

    const ScreenRect bounds = virtual_screen_bounds();
    window = CreateWindowExW(
        WS_EX_TOPMOST,
        class_name,
        L"shadertoy-to-scr",
        WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        bounds.x,
        bounds.y,
        bounds.width,
        bounds.height,
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (window == nullptr) {
        error = "failed to create screensaver window";
        return false;
    }

    SetWindowPos(
        window,
        HWND_TOPMOST,
        bounds.x,
        bounds.y,
        bounds.width,
        bounds.height,
        SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    SetForegroundWindow(window);
    ShowCursor(FALSE);
    return true;
}

bool initialize(HINSTANCE instance, AppState& app, std::string& error) {
    if (!create_saver_window(instance, app.window, error)) {
        return false;
    }
    record_initial_mouse_position(app.window, app);
    if (!create_gl_context(app.window, app.device_context, app.gl_context, error)) {
        return false;
    }
    if (!load_gl_api(app.gl, error)) {
        return false;
    }
    auto package = load_embedded_or_default_package();
    app.frame_limit = package.frame_limit;
    app.render_scale = package.render_scale;
    apply_frame_limit(app);
    if (!create_program(app.gl, package.shader_source, app.program, error)) {
        return false;
    }
    if (!create_fullscreen_geometry(app.gl, app.geometry, error)) {
        return false;
    }
    app.fallback_2d_texture = create_fallback_texture();
    app.fallback_cube_texture = create_fallback_cube_texture();
    initialize_static_uniforms(app);
    update_viewport_from_window(app);

    app.start_time = std::chrono::steady_clock::now();
    app.previous_frame_time = app.start_time;
    app.next_frame_time = app.start_time;
    return true;
}

void cleanup(AppState& app) {
    destroy_render_target(app);
    delete_fullscreen_geometry(app.gl, app.geometry);
    if (app.program.id != 0 && app.gl.delete_program != nullptr) {
        app.gl.delete_program(app.program.id);
        app.program.id = 0;
    }
    if (app.fallback_2d_texture != 0) {
        glDeleteTextures(1, &app.fallback_2d_texture);
        app.fallback_2d_texture = 0;
    }
    if (app.fallback_cube_texture != 0) {
        glDeleteTextures(1, &app.fallback_cube_texture);
        app.fallback_cube_texture = 0;
    }
    if (app.gl_context != nullptr) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(app.gl_context);
        app.gl_context = nullptr;
    }
    if (app.window != nullptr && app.device_context != nullptr) {
        ReleaseDC(app.window, app.device_context);
        app.device_context = nullptr;
    }
    ShowCursor(TRUE);
}

bool is_config_request(LPWSTR command_line) {
    std::wstring args = command_line == nullptr ? L"" : command_line;
    return args.find(L"/c") != std::wstring::npos || args.find(L"-c") != std::wstring::npos;
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    enable_dpi_awareness();

    if (is_config_request(GetCommandLineW())) {
        MessageBoxA(nullptr, "This screensaver does not have configurable options yet.", "shadertoy-to-scr", MB_OK);
        return 0;
    }

    std::string error;
    if (!initialize(instance, g_app, error)) {
        show_error(error);
        cleanup(g_app);
        return 1;
    }

    MSG message{};
    while (g_app.running) {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) != FALSE) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        render_frame(g_app);
    }

    cleanup(g_app);
    return 0;
}
