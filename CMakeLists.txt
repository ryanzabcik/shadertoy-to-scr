cmake_minimum_required(VERSION 3.24)

project(shadertoy_to_scr VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(STSCR_BUILD_TESTS "Build validation tests" ON)

add_library(stscr_core
    src/package/Package.cpp
    src/shader/ShadertoyTranslator.cpp
    src/util/FileIo.cpp
)

target_include_directories(stscr_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(stscr_core PUBLIC cxx_std_20)

function(stscr_configure_target target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    if(MINGW)
        target_link_options(${target} PRIVATE -static)
    endif()
endfunction()

stscr_configure_target(stscr_core)

add_executable(stscr_packager src/cli/main.cpp)
target_link_libraries(stscr_packager PRIVATE stscr_core)
stscr_configure_target(stscr_packager)

if(WIN32)
    add_executable(stscr_runtime WIN32 src/runtime/main_win32.cpp)
    target_link_libraries(stscr_runtime PRIVATE stscr_core opengl32 gdi32 user32)
    stscr_configure_target(stscr_runtime)

    add_custom_command(TARGET stscr_runtime POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
            "$<TARGET_FILE:stscr_runtime>"
            "$<TARGET_FILE_DIR:stscr_runtime>/stscr_runtime.scr"
        COMMENT "Creating .scr copy of screensaver runtime"
    )
endif()

if(STSCR_BUILD_TESTS)
    enable_testing()

    add_executable(stscr_tests
        tests/test_main.cpp
    )
    target_link_libraries(stscr_tests PRIVATE stscr_core)
    stscr_configure_target(stscr_tests)

    add_test(NAME stscr_tests COMMAND stscr_tests)
endif()
