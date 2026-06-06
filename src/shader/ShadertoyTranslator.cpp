#include "stscr/shader/ShadertoyTranslator.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace stscr::shader {

namespace {

bool contains_main_image(const std::string& source) {
    return source.find("mainImage") != std::string::npos;
}

bool contains_forbidden_version_directive(const std::string& source) {
    return source.find("#version") != std::string::npos;
}

bool is_identifier_char(char value) {
    return std::isalnum(static_cast<unsigned char>(value)) != 0 || value == '_';
}

bool contains_call_to(const std::string& source, std::string_view name) {
    std::size_t position = 0;
    while ((position = source.find(name, position)) != std::string::npos) {
        const bool has_left_boundary = position == 0 || !is_identifier_char(source[position - 1]);
        const auto after_name = position + name.size();
        if (has_left_boundary && after_name < source.size() && source[after_name] == '(') {
            return true;
        }
        position = after_name;
    }
    return false;
}

std::size_t skip_space(const std::string& source, std::size_t position) {
    while (position < source.size() && std::isspace(static_cast<unsigned char>(source[position])) != 0) {
        ++position;
    }
    return position;
}

std::string strip_line_comments(const std::string& source) {
    std::string stripped;
    stripped.reserve(source.size());

    bool in_line_comment = false;
    bool in_block_comment = false;
    for (std::size_t i = 0; i < source.size(); ++i) {
        const char current = source[i];
        const char next = i + 1 < source.size() ? source[i + 1] : '\0';

        if (in_line_comment) {
            if (current == '\n') {
                in_line_comment = false;
                stripped += current;
            } else {
                stripped += ' ';
            }
        } else if (in_block_comment) {
            if (current == '*' && next == '/') {
                in_block_comment = false;
                stripped += "  ";
                ++i;
            } else {
                stripped += current == '\n' ? '\n' : ' ';
            }
        } else if (current == '/' && next == '/') {
            in_line_comment = true;
            stripped += "  ";
            ++i;
        } else if (current == '/' && next == '*') {
            in_block_comment = true;
            stripped += "  ";
            ++i;
        } else {
            stripped += current;
        }
    }

    return stripped;
}

bool starts_identifier_at(const std::string& source, std::size_t position, std::string_view identifier) {
    if (position + identifier.size() > source.size() || source.compare(position, identifier.size(), identifier) != 0) {
        return false;
    }
    const bool left_ok = position == 0 || !is_identifier_char(source[position - 1]);
    const auto right = position + identifier.size();
    const bool right_ok = right >= source.size() || !is_identifier_char(source[right]);
    return left_ok && right_ok;
}

bool read_channel_argument(const std::string& source, std::size_t position, int& channel, std::size_t& comma_position) {
    position = skip_space(source, position);
    constexpr std::string_view prefix = "iChannel";
    if (position + prefix.size() + 1 > source.size() || source.compare(position, prefix.size(), prefix) != 0) {
        return false;
    }

    const char channel_char = source[position + prefix.size()];
    if (channel_char < '0' || channel_char > '3') {
        return false;
    }

    const auto after_channel = position + prefix.size() + 1;
    if (after_channel < source.size() && is_identifier_char(source[after_channel])) {
        return false;
    }

    const auto comma = skip_space(source, after_channel);
    if (comma >= source.size() || source[comma] != ',') {
        return false;
    }

    channel = channel_char - '0';
    comma_position = comma;
    return true;
}

std::string rewrite_channel_texture_calls(const std::string& source) {
    std::string rewritten;
    rewritten.reserve(source.size());

    for (std::size_t i = 0; i < source.size();) {
        if (starts_identifier_at(source, i, "textureLod") || starts_identifier_at(source, i, "texture")) {
            const bool is_lod = starts_identifier_at(source, i, "textureLod");
            const std::string_view function_name = is_lod ? std::string_view("textureLod") : std::string_view("texture");
            const auto open = skip_space(source, i + function_name.size());

            int channel = -1;
            std::size_t comma = std::string::npos;
            if (open < source.size() && source[open] == '(' && read_channel_argument(source, open + 1, channel, comma)) {
                rewritten += "stscr_";
                rewritten += is_lod ? "textureLod" : "texture";
                rewritten += static_cast<char>('0' + channel);
                rewritten += '(';
                i = comma + 1;
                continue;
            }
        }

        rewritten += source[i++];
    }

    return rewritten;
}

bool contains_raw_channel_reference(const std::string& source) {
    for (std::size_t i = 0; i < source.size(); ++i) {
        if (starts_identifier_at(source, i, "iChannel0") || starts_identifier_at(source, i, "iChannel1") ||
            starts_identifier_at(source, i, "iChannel2") || starts_identifier_at(source, i, "iChannel3")) {
            return true;
        }
    }
    return false;
}

std::size_t previous_token_start(const std::string& source, std::size_t position) {
    while (position > 0 && std::isspace(static_cast<unsigned char>(source[position - 1])) != 0) {
        --position;
    }
    while (position > 0 && is_identifier_char(source[position - 1])) {
        --position;
    }
    return position;
}

std::size_t find_matching_paren(const std::string& source, std::size_t open_position) {
    int depth = 0;
    for (std::size_t i = open_position; i < source.size(); ++i) {
        if (source[i] == '(') {
            ++depth;
        } else if (source[i] == ')') {
            --depth;
            if (depth == 0) {
                return i;
            }
        }
    }
    return std::string::npos;
}

bool next_non_space_is_function_body(const std::string& source, std::size_t position) {
    while (position < source.size() && std::isspace(static_cast<unsigned char>(source[position])) != 0) {
        ++position;
    }
    return position < source.size() && source[position] == '{';
}

std::string trim(std::string value) {
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front())) != 0) {
        value.erase(value.begin());
    }
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back())) != 0) {
        value.pop_back();
    }
    return value;
}

bool looks_like_control_statement(const std::string& name) {
    return name == "if" || name == "for" || name == "while" || name == "switch";
}

bool is_builtin_type(const std::string& type) {
    static const std::vector<std::string> builtins = {
        "void", "bool", "int", "float",
        "vec2", "vec3", "vec4",
        "ivec2", "ivec3", "ivec4",
        "bvec2", "bvec3", "bvec4",
        "mat2", "mat3", "mat4",
        "sampler2D", "samplerCube",
    };
    return std::find(builtins.begin(), builtins.end(), type) != builtins.end();
}

int vector_width(const std::string& type) {
    if (type == "float" || type == "int" || type == "bool") {
        return 1;
    }
    if (type.size() == 4 && (type[0] == 'v' || type[0] == 'i' || type[0] == 'b') && type[1] == 'e' &&
        type[2] == 'c' && type[3] >= '2' && type[3] <= '4') {
        return type[3] - '0';
    }
    return 0;
}

std::string vector_type_for_width(int width) {
    if (width == 1) {
        return "float";
    }
    if (width >= 2 && width <= 4) {
        return "vec" + std::to_string(width);
    }
    return {};
}

std::vector<std::string> split_parameters(const std::string& parameters) {
    std::vector<std::string> result;
    std::string current;
    int paren_depth = 0;
    for (const char value : parameters) {
        if (value == '(') {
            ++paren_depth;
        } else if (value == ')') {
            --paren_depth;
        }

        if (value == ',' && paren_depth == 0) {
            result.push_back(trim(current));
            current.clear();
        } else {
            current += value;
        }
    }
    if (!trim(current).empty()) {
        result.push_back(trim(current));
    }
    return result;
}

std::string first_type_token(const std::string& parameter) {
    std::istringstream stream(parameter);
    std::string token;
    while (stream >> token) {
        if (token == "const" || token == "in" || token == "out" || token == "inout" || token == "uniform") {
            continue;
        }
        return token;
    }
    return {};
}

bool uses_only_builtin_signature_types(const std::string& return_type, const std::string& parameters) {
    if (!is_builtin_type(return_type)) {
        return false;
    }

    const auto trimmed_parameters = trim(parameters);
    if (trimmed_parameters.empty() || trimmed_parameters == "void") {
        return true;
    }

    const auto split = split_parameters(parameters);
    return std::all_of(split.begin(), split.end(), [](const std::string& parameter) {
        return is_builtin_type(first_type_token(parameter));
    });
}

std::string normalize_signature(std::string signature) {
    std::replace_if(signature.begin(), signature.end(), [](char value) {
        return std::isspace(static_cast<unsigned char>(value)) != 0;
    }, ' ');

    std::string normalized;
    bool previous_space = false;
    for (char value : signature) {
        if (value == ' ') {
            if (!previous_space) {
                normalized += value;
            }
            previous_space = true;
        } else {
            normalized += value;
            previous_space = false;
        }
    }
    return trim(normalized);
}

std::string read_identifier(const std::string& source, std::size_t& position) {
    position = skip_space(source, position);
    const auto start = position;
    if (position < source.size() && (std::isalpha(static_cast<unsigned char>(source[position])) != 0 ||
                                     source[position] == '_')) {
        ++position;
        while (position < source.size() && is_identifier_char(source[position])) {
            ++position;
        }
    }
    return source.substr(start, position - start);
}

std::vector<std::string> collect_function_prototypes(const std::string& source) {
    const auto stripped = strip_line_comments(source);
    std::vector<std::string> prototypes;

    for (std::size_t open = stripped.find('('); open != std::string::npos; open = stripped.find('(', open + 1)) {
        const auto name_start = previous_token_start(stripped, open);
        const auto name = trim(stripped.substr(name_start, open - name_start));
        if (name.empty() || looks_like_control_statement(name)) {
            continue;
        }

        const auto return_start = previous_token_start(stripped, name_start);
        const auto return_type = trim(stripped.substr(return_start, name_start - return_start));
        if (return_type.empty() || return_type[0] == '#') {
            continue;
        }

        const auto close = find_matching_paren(stripped, open);
        if (close == std::string::npos || !next_non_space_is_function_body(stripped, close + 1)) {
            continue;
        }

        const auto parameters = stripped.substr(open + 1, close - open - 1);
        if (!uses_only_builtin_signature_types(return_type, parameters)) {
            continue;
        }

        auto signature = normalize_signature(stripped.substr(return_start, close + 1 - return_start));
        if (signature.find('=') == std::string::npos) {
            prototypes.push_back(signature + ";");
        }
    }

    return prototypes;
}

using SymbolTypes = std::unordered_map<std::string, std::string>;

void collect_function_return_types(const std::string& source, SymbolTypes& symbols) {
    for (const auto& prototype : collect_function_prototypes(source)) {
        std::size_t position = 0;
        const auto return_type = read_identifier(prototype, position);
        const auto name = read_identifier(prototype, position);
        if (is_builtin_type(return_type) && !name.empty()) {
            symbols[name] = return_type;
        }
    }
}

void collect_variable_types_from_line(const std::string& line, SymbolTypes& symbols) {
    std::size_t position = 0;
    const auto type = read_identifier(line, position);
    if (!is_builtin_type(type) || vector_width(type) == 0) {
        return;
    }

    while (position < line.size()) {
        auto name = read_identifier(line, position);
        if (name.empty()) {
            break;
        }
        symbols[name] = type;

        position = line.find(',', position);
        if (position == std::string::npos) {
            break;
        }
        ++position;
    }
}

int swizzle_width_at_end(const std::string& expression) {
    const auto dot = expression.find_last_of('.');
    if (dot == std::string::npos || dot + 1 >= expression.size()) {
        return 0;
    }

    int width = 0;
    for (std::size_t i = dot + 1; i < expression.size(); ++i) {
        const char value = expression[i];
        const bool is_swizzle = value == 'x' || value == 'y' || value == 'z' || value == 'w' || value == 'r' ||
                                value == 'g' || value == 'b' || value == 'a' || value == 's' || value == 't' ||
                                value == 'p' || value == 'q';
        if (!is_swizzle) {
            return 0;
        }
        ++width;
    }
    return width;
}

std::string strip_wrapping_parentheses(std::string expression) {
    expression = trim(expression);
    while (expression.size() >= 2 && expression.front() == '(' && expression.back() == ')') {
        const auto close = find_matching_paren(expression, 0);
        if (close != expression.size() - 1) {
            break;
        }
        expression = trim(expression.substr(1, expression.size() - 2));
    }
    return expression;
}

int infer_expression_width(const std::string& expression, const SymbolTypes& symbols) {
    const auto trimmed = strip_wrapping_parentheses(expression);
    const int swizzle_width = swizzle_width_at_end(trimmed);
    if (swizzle_width != 0) {
        return swizzle_width;
    }

    std::size_t position = 0;
    const auto name = read_identifier(trimmed, position);
    if (name.empty()) {
        return 0;
    }

    const auto after_name = skip_space(trimmed, position);
    if (after_name < trimmed.size() && trimmed[after_name] == '(') {
        if (name == "texture" || name == "textureLod" || name.rfind("stscr_texture", 0) == 0) {
            return 4;
        }
        if (name.size() == 4 && name[0] == 'v' && name[1] == 'e' && name[2] == 'c' && name[3] >= '2' &&
            name[3] <= '4') {
            return name[3] - '0';
        }
    }

    const auto found = symbols.find(name);
    if (found != symbols.end()) {
        return vector_width(found->second);
    }

    return 0;
}

std::string normalize_expression_to_target(const std::string& expression, const std::string& target_type, const SymbolTypes& symbols) {
    const int target_width = vector_width(target_type);
    const int expression_width = infer_expression_width(expression, symbols);
    if (target_width > 0 && expression_width > target_width) {
        return vector_type_for_width(target_width) + "(" + trim(expression) + ")";
    }
    return expression;
}

std::string normalize_line_vector_truncation(const std::string& line, const SymbolTypes& symbols, const std::string& return_type) {
    const auto semicolon = line.find(';');
    if (semicolon == std::string::npos) {
        return line;
    }

    std::size_t position = 0;
    const auto first = read_identifier(line, position);

    if (is_builtin_type(first) && vector_width(first) > 0) {
        const auto equals = line.find('=', position);
        if (equals != std::string::npos && equals < semicolon) {
            const auto prefix = line.substr(0, equals + 1);
            const auto expression = line.substr(equals + 1, semicolon - equals - 1);
            return prefix + normalize_expression_to_target(expression, first, symbols) + line.substr(semicolon);
        }
    }

    if (first == "return" && !return_type.empty()) {
        const auto expression = line.substr(position, semicolon - position);
        return line.substr(0, position) + " " + normalize_expression_to_target(expression, return_type, symbols) +
               line.substr(semicolon);
    }

    const auto equals = line.find('=');
    if (equals != std::string::npos && equals < semicolon) {
        std::size_t lhs_position = 0;
        const auto lhs = read_identifier(line, lhs_position);
        const auto found = symbols.find(lhs);
        if (found != symbols.end()) {
            const auto expression = line.substr(equals + 1, semicolon - equals - 1);
            return line.substr(0, equals + 1) + normalize_expression_to_target(expression, found->second, symbols) +
                   line.substr(semicolon);
        }
    }

    return line;
}

std::string normalize_implicit_vector_truncation(const std::string& source) {
    SymbolTypes symbols;
    collect_function_return_types(source, symbols);

    std::istringstream input(source);
    std::ostringstream output;
    std::string line;
    std::string current_return_type;

    while (std::getline(input, line)) {
        std::size_t position = 0;
        const auto possible_return_type = read_identifier(line, position);
        read_identifier(line, position);
        const auto after_name = skip_space(line, position);
        if (is_builtin_type(possible_return_type) && after_name < line.size() && line[after_name] == '(') {
            const auto close = find_matching_paren(line, after_name);
            if (close != std::string::npos && next_non_space_is_function_body(line, close + 1)) {
                current_return_type = possible_return_type;
            }
        }

        const auto normalized = normalize_line_vector_truncation(line, symbols, current_return_type);
        collect_variable_types_from_line(normalized, symbols);
        output << normalized << '\n';

        if (line.find('}') != std::string::npos && line.find('{') == std::string::npos) {
            current_return_type.clear();
        }
    }

    return output.str();
}

bool defines_function(const std::string& source, std::string_view name) {
    const auto prototypes = collect_function_prototypes(source);
    const std::string needle = std::string(name) + "(";
    return std::any_of(prototypes.begin(), prototypes.end(), [&](const std::string& prototype) {
        return prototype.find(needle) != std::string::npos;
    });
}

void append_compatibility_library(const std::string& source, std::string& output) {
    const bool needs_fbm = contains_call_to(source, "fbm") && !defines_function(source, "fbm");
    const bool needs_noise = (contains_call_to(source, "noise") || needs_fbm) && !defines_function(source, "noise");
    const bool needs_hash1 = (contains_call_to(source, "hash1") || needs_noise) && !defines_function(source, "hash1");
    const bool needs_saturate = contains_call_to(source, "saturate") && !defines_function(source, "saturate");
    const bool needs_line = contains_call_to(source, "line") && !defines_function(source, "line");

    if (needs_saturate) {
        output += "float saturate(float value) { return clamp(value, 0.0, 1.0); }\n";
        output += "vec2 saturate(vec2 value) { return clamp(value, 0.0, 1.0); }\n";
        output += "vec3 saturate(vec3 value) { return clamp(value, 0.0, 1.0); }\n";
        output += "vec4 saturate(vec4 value) { return clamp(value, 0.0, 1.0); }\n";
    }
    if (needs_hash1) {
        output += "float hash1(float value) { return fract(sin(value * 127.1) * 43758.5453123); }\n";
        output += "float hash1(vec2 value) { return fract(sin(dot(value, vec2(127.1, 311.7))) * 43758.5453123); }\n";
        output += "float hash1(vec3 value) { return fract(sin(dot(value, vec3(127.1, 311.7, 74.7))) * 43758.5453123); }\n";
    }
    if (needs_noise) {
        output += "float noise(vec2 p) {\n";
        output += "    vec2 i = floor(p);\n";
        output += "    vec2 f = fract(p);\n";
        output += "    vec2 u = f * f * (3.0 - 2.0 * f);\n";
        output += "    return mix(mix(hash1(i + vec2(0.0, 0.0)), hash1(i + vec2(1.0, 0.0)), u.x),\n";
        output += "               mix(hash1(i + vec2(0.0, 1.0)), hash1(i + vec2(1.0, 1.0)), u.x), u.y);\n";
        output += "}\n";
        output += "float noise(vec3 p) {\n";
        output += "    vec3 i = floor(p);\n";
        output += "    vec3 f = fract(p);\n";
        output += "    vec3 u = f * f * (3.0 - 2.0 * f);\n";
        output += "    return mix(mix(mix(hash1(i + vec3(0.0, 0.0, 0.0)), hash1(i + vec3(1.0, 0.0, 0.0)), u.x),\n";
        output += "                   mix(hash1(i + vec3(0.0, 1.0, 0.0)), hash1(i + vec3(1.0, 1.0, 0.0)), u.x), u.y),\n";
        output += "               mix(mix(hash1(i + vec3(0.0, 0.0, 1.0)), hash1(i + vec3(1.0, 0.0, 1.0)), u.x),\n";
        output += "                   mix(hash1(i + vec3(0.0, 1.0, 1.0)), hash1(i + vec3(1.0, 1.0, 1.0)), u.x), u.y), u.z);\n";
        output += "}\n";
    }
    if (needs_fbm) {
        output += "float fbm(vec2 p) {\n";
        output += "    float value = 0.0;\n";
        output += "    float amplitude = 0.5;\n";
        output += "    for (int i = 0; i < 5; ++i) { value += amplitude * noise(p); p *= 2.02; amplitude *= 0.5; }\n";
        output += "    return value;\n";
        output += "}\n";
        output += "float fbm(vec3 p) {\n";
        output += "    float value = 0.0;\n";
        output += "    float amplitude = 0.5;\n";
        output += "    for (int i = 0; i < 5; ++i) { value += amplitude * noise(p); p *= 2.02; amplitude *= 0.5; }\n";
        output += "    return value;\n";
        output += "}\n";
    }
    if (needs_line) {
        output += "float line(vec2 p, vec2 a, vec2 b) {\n";
        output += "    vec2 pa = p - a;\n";
        output += "    vec2 ba = b - a;\n";
        output += "    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);\n";
        output += "    return length(pa - ba * h);\n";
        output += "}\n";
    }
}

void append_channel_compatibility(std::string& output) {
    for (int channel = 0; channel < 4; ++channel) {
        output += "uniform sampler2D stscr_iChannel2D";
        output += static_cast<char>('0' + channel);
        output += ";\n";
        output += "uniform samplerCube stscr_iChannelCube";
        output += static_cast<char>('0' + channel);
        output += ";\n";
    }

    for (int channel = 0; channel < 4; ++channel) {
        const auto digit = static_cast<char>('0' + channel);
        output += "vec4 stscr_texture";
        output += digit;
        output += "(vec2 coord) { return texture(stscr_iChannel2D";
        output += digit;
        output += ", coord); }\n";
        output += "vec4 stscr_texture";
        output += digit;
        output += "(vec2 coord, float bias) { return texture(stscr_iChannel2D";
        output += digit;
        output += ", coord, bias); }\n";
        output += "vec4 stscr_texture";
        output += digit;
        output += "(vec3 coord) { return texture(stscr_iChannelCube";
        output += digit;
        output += ", coord); }\n";
        output += "vec4 stscr_texture";
        output += digit;
        output += "(vec3 coord, float bias) { return texture(stscr_iChannelCube";
        output += digit;
        output += ", coord, bias); }\n";
        output += "vec4 stscr_textureLod";
        output += digit;
        output += "(vec2 coord, float lod) { return textureLod(stscr_iChannel2D";
        output += digit;
        output += ", coord, lod); }\n";
        output += "vec4 stscr_textureLod";
        output += digit;
        output += "(vec3 coord, float lod) { return textureLod(stscr_iChannelCube";
        output += digit;
        output += ", coord, lod); }\n";
    }
}

}  // namespace

TranslationResult translate_fragment_shader(const std::string& source) {
    if (source.empty()) {
        return {false, {}, "shader source is empty"};
    }

    if (contains_forbidden_version_directive(source)) {
        return {false, {}, "shader source must not include a #version directive"};
    }

    if (!contains_main_image(source)) {
        return {false, {}, "shader source must define Shadertoy entry point mainImage(out vec4, in vec2)"};
    }

    const auto channel_rewritten_source = rewrite_channel_texture_calls(source);
    if (contains_raw_channel_reference(strip_line_comments(channel_rewritten_source))) {
        return {
            false,
            {},
            "unsupported direct iChannel usage; only texture(iChannelN, ...) and textureLod(iChannelN, ...) are supported"};
    }

    const auto rewritten_source = normalize_implicit_vector_truncation(channel_rewritten_source);

    std::string translated;
    translated.reserve(rewritten_source.size() + 4096);
    translated += "#version 130\n";
    translated += "out vec4 stscr_FragColor;\n";
    translated += "uniform vec3 iResolution;\n";
    translated += "uniform float iTime;\n";
    translated += "uniform float iTimeDelta;\n";
    translated += "uniform int iFrame;\n";
    translated += "uniform vec4 iMouse;\n";
    translated += "uniform vec4 iDate;\n";
    translated += "uniform float iSampleRate;\n";
    translated += "uniform float iChannelTime[4];\n";
    translated += "uniform vec3 iChannelResolution[4];\n";
    append_channel_compatibility(translated);
    translated += "\n";

    for (const auto& prototype : collect_function_prototypes(rewritten_source)) {
        translated += prototype;
        translated += "\n";
    }
    append_compatibility_library(rewritten_source, translated);
    translated += "\n";

    translated += rewritten_source;
    translated += "\n\n";
    translated += "void main() {\n";
    translated += "    vec4 color = vec4(0.0);\n";
    translated += "    mainImage(color, gl_FragCoord.xy);\n";
    translated += "    stscr_FragColor = color;\n";
    translated += "}\n";

    return {true, std::move(translated), {}};
}

}  // namespace stscr::shader
