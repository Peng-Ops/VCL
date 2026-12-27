cmake_minimum_required(VERSION 3.24)
project(VCX_Landscape LANGUAGES C CXX)
include(FetchContent)
# yaml-cpp 0.8 predates CMake 4. GLAD uses its bundled OpenGL registry.
set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
find_package(Python 3.7 REQUIRED COMPONENTS Interpreter)
find_package(Threads REQUIRED)
# Some MinGW packages ship curl without a CA bundle. Use a verified local
# bundle when available, without changing the user's global TLS settings.
if(MINGW AND NOT CMAKE_TLS_CAINFO AND NOT DEFINED ENV{CMAKE_TLS_CAINFO})
    execute_process(COMMAND "${Python_EXECUTABLE}" -c
        "import certifi,pathlib; print(pathlib.Path(certifi.where()).as_posix())"
        OUTPUT_VARIABLE ca_file OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(EXISTS "${ca_file}")
        set(CMAKE_TLS_CAINFO "${ca_file}")
    endif()
endif()
set(GLFW_BUILD_DOCS OFF CACHE BOOL "")
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "")
set(GLFW_BUILD_TESTS OFF CACHE BOOL "")
set(GLFW_INSTALL OFF CACHE BOOL "")
set(SPDLOG_FMT_EXTERNAL ON CACHE BOOL "")
set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "")
set(YAML_CPP_INSTALL OFF CACHE BOOL "")

function(lab_dependency name archive hash)
    FetchContent_Declare(${name}
        URL "https://codeload.github.com/${archive}"
        URL_HASH "SHA256=${hash}"
        ${ARGN})
endfunction()

lab_dependency(glfw glfw/glfw/tar.gz/3.4
    c038d34200234d071fae9345bc455e4a8f2f544ab60150765d7704e08f3dac01)
lab_dependency(glad Dav1dde/glad/tar.gz/v0.1.36
    8470ed1b0e9fbe88e10c34770505c8a1dc8ccb78cadcf673331aaf5224f963d2 SOURCE_SUBDIR headers_only)
lab_dependency(imgui ocornut/imgui/tar.gz/v1.89.9
    1acc27a778b71d859878121a3f7b287cd81c29d720893d2b2bf74455bf9d52d6 SOURCE_SUBDIR headers_only)
lab_dependency(glm g-truc/glm/tar.gz/1.0.0
    e51f6c89ff33b7cfb19daafb215f293d106cd900f8d681b9b1295312ccadbd23 SOURCE_SUBDIR headers_only)
lab_dependency(fmt fmtlib/fmt/tar.gz/11.1.4
    ac366b7b4c2e9f0dde63a59b3feb5ee59b67974b14ee5dc9ea8ad78aa2c1ee1e)
lab_dependency(spdlog gabime/spdlog/tar.gz/v1.15.2
    7a80896357f3e8e920e85e92633b14ba0f229c506e6f978578bdc35ba09e9a5d)
lab_dependency(yaml-cpp jbeder/yaml-cpp/tar.gz/0.8.0
    fbe74bbdcee21d656715688706da3c8becfd946d92cd44705cc6098bb23b3a16)
lab_dependency(stb nothings/stb/tar.gz/f0569113c93ad095470c54bf34a17b36646bbbb5
    4d05c96640ae3a8cbdafdad8d344b50ce610802f78aee80154acdb8e266282e0 SOURCE_SUBDIR headers_only)
lab_dependency(tinyobjloader tinyobjloader/tinyobjloader/tar.gz/v2.0.0rc13
    0feb92b838f8ce4aa6eb0ccc32dff30cb64a891e0ec3bde837fca49c78d44334 SOURCE_SUBDIR headers_only)
FetchContent_MakeAvailable(glfw glad imgui glm fmt spdlog yaml-cpp stb tinyobjloader)
# GCC 15 no longer includes <cstdint> transitively for yaml-cpp's emitter.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set_source_files_properties("${yaml-cpp_SOURCE_DIR}/src/emitterutils.cpp"
        TARGET_DIRECTORY yaml-cpp PROPERTIES COMPILE_OPTIONS "-include;cstdint")
endif()

add_custom_command(OUTPUT "${glad_BINARY_DIR}/src/glad.c" "${glad_BINARY_DIR}/include/glad/glad.h"
    COMMAND "${Python_EXECUTABLE}" -X utf8 -m glad --generator=c --reproducible
            --extensions= --out-path=${glad_BINARY_DIR}
    WORKING_DIRECTORY "${glad_SOURCE_DIR}" VERBATIM)
add_library(glad STATIC "${glad_BINARY_DIR}/src/glad.c")
target_include_directories(glad PUBLIC "${glad_BINARY_DIR}/include")
target_link_libraries(glad PRIVATE ${CMAKE_DL_LIBS})

add_library(lab_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    src/3rdparty/imgui_impl_glfw.cpp src/3rdparty/imgui_impl_opengl3.cpp)
target_include_directories(lab_imgui PUBLIC ${imgui_SOURCE_DIR})
target_link_libraries(lab_imgui PRIVATE glfw ${CMAKE_DL_LIBS})

set(lab_dir src/VCX/Labs/6-NPRScene)
file(GLOB lab_sources CONFIGURE_DEPENDS
    src/VCX/Engine/*.cpp src/VCX/Engine/GL/*.cpp
    ${lab_dir}/*.cpp)
add_executable(lab6 ${lab_sources}
    src/VCX/Labs/Common/UI.cpp src/VCX/Labs/Common/ImGuiHelper.cpp
    src/VCX/Labs/3-Rendering/SceneObject.cpp
    src/3rdparty/stb_image.cpp src/3rdparty/tiny_obj_loader.cpp)
target_compile_features(lab6 PRIVATE cxx_std_20)
target_include_directories(lab6 PRIVATE src/VCX src/3rdparty
    ${glm_SOURCE_DIR} ${stb_SOURCE_DIR} ${tinyobjloader_SOURCE_DIR})
target_link_libraries(lab6 PRIVATE lab_imgui glfw glad fmt::fmt spdlog::spdlog yaml-cpp Threads::Threads)
if(MSVC)
    target_compile_options(lab6 PRIVATE /utf-8 /bigobj)
elseif(MINGW)
    target_link_options(lab6 PRIVATE -static -municode)
elseif(APPLE)
    target_compile_definitions(lab6 PRIVATE PLATFORM_MACOSX)
endif()

# Keep runtime files next to the binary, including shader-only edits.
set(runtime "${CMAKE_CURRENT_BINARY_DIR}/bin")
set_target_properties(lab6 PROPERTIES RUNTIME_OUTPUT_DIRECTORY "$<1:${runtime}>")
function(lab_assets source dest)
    file(GLOB_RECURSE files CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/${source}" "${source}/*")
    foreach(file IN LISTS files)
        configure_file("${source}/${file}" "${runtime}/assets/${dest}/${file}" COPYONLY)
    endforeach()
endfunction()
lab_assets(assets/fonts fonts)
lab_assets(assets/scenes/gallery scenes/gallery)
lab_assets(assets/scenes/rivermeadow scenes/rivermeadow)
lab_assets(${lab_dir}/shaders shaders/lab6)
foreach(size 32 48)
    set(icon "assets/images/vcl-logo-${size}x${size}.png")
    configure_file("${icon}" "${runtime}/${icon}" COPYONLY)
endforeach()

# Keep notices alongside the self-contained runtime directory.
configure_file(LICENSE "${runtime}/licenses/VCX.txt" COPYONLY)
foreach(dep glfw glad imgui glm fmt spdlog yaml-cpp stb tinyobjloader)
    foreach(notice LICENSE LICENSE.md LICENSE.txt copying.txt)
        if(EXISTS "${${dep}_SOURCE_DIR}/${notice}")
            configure_file("${${dep}_SOURCE_DIR}/${notice}" "${runtime}/licenses/${dep}.txt" COPYONLY)
            break()
        endif()
    endforeach()
endforeach()

enable_testing()
add_test(NAME lab6_cli COMMAND lab6 --help)
# Real rendering needs a desktop GL context, plus Pillow for the pixel checks.
option(LAB6_RENDER_TESTS "Enable the Lab 6 GPU regression suite" OFF)
if(LAB6_RENDER_TESTS)
    add_test(NAME lab6_gallery COMMAND "${Python_EXECUTABLE}" -X utf8
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_lab6.py" "$<TARGET_FILE:lab6>")
endif()
