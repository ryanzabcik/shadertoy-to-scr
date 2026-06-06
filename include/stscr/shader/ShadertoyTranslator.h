#pragma once

#include <string>

namespace stscr::shader {

struct TranslationResult {
    bool ok = false;
    std::string glsl_source;
    std::string error;
};

TranslationResult translate_fragment_shader(const std::string& source);

}  // namespace stscr::shader
