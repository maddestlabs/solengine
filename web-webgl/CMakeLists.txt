cmake_minimum_required(VERSION 3.20)
project(solengine_webgl_project VERSION 0.1.0 LANGUAGES C CXX)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "web-webgl/CMakeLists.txt is an Emscripten-only WebGL2 build project. Run via emcmake cmake.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

get_filename_component(SOLENGINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

# Safari 15.2+ / older iPad compatible flags:
# - Omit -msimd128 (WASM SIMD requires Safari 16.4+)
# - Single-threaded (no -pthread / SharedArrayBuffer / COOP-COEP requirement)
# - -fwasm-exceptions (supported in Safari 15.2+, Chrome 95+, Firefox 100+)
add_compile_options(-Wall -Wextra -O3 -fwasm-exceptions -flto)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)

option(SOLENGINE_ENABLE_TTS "Bundle Kanti Tiny offline TTS (~254 KB) for opt-in Show Me hint narration" ON)

# 0. Bundled libxmp-lite 4.7.4 Tracker Music Player (.mod, .xm, .it, .s3m)
add_subdirectory(${SOLENGINE_ROOT}/third_party/libxmp-lite ${CMAKE_BINARY_DIR}/libxmp-lite EXCLUDE_FROM_ALL)

# 0b. Optional Bundled Kanti Tiny Offline TTS (Apache-2.0, ~254 KB, pure C99)
if(SOLENGINE_ENABLE_TTS AND EXISTS "${SOLENGINE_ROOT}/third_party/kanti-tts/CMakeLists.txt")
    add_subdirectory(${SOLENGINE_ROOT}/third_party/kanti-tts ${CMAKE_BINARY_DIR}/kanti-tts EXCLUDE_FROM_ALL)
endif()

# Shared source lists (single source of truth with root CMakeLists.txt)
set(SOLENGINE_SRC_ROOT "${SOLENGINE_ROOT}")
include("${SOLENGINE_ROOT}/cmake/solengine_sources.cmake")

# 1. Standalone Eatscript Scripting & Host ABI Library
add_library(eats_script STATIC ${SOLENGINE_EATS_SCRIPT_SOURCES})
target_include_directories(eats_script PUBLIC
    ${SOLENGINE_ROOT}/include
)

# 2. SolEngine Core Library + Isolated WebGL2 Backend
add_library(solengine_core STATIC
    ${SOLENGINE_GAME_SOURCES}
    ${SOLENGINE_AUDIO_SOURCES}
    ${SOLENGINE_CORE_SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/webgl_batch_backend.cpp
)
target_include_directories(solengine_core PUBLIC
    ${SOLENGINE_ROOT}/include
    ${SOLENGINE_ROOT}/third_party/miniaudio
    ${SOLENGINE_ROOT}/third_party/glfw/include
    ${SOLENGINE_ROOT}/third_party/stb
)
target_compile_definitions(solengine_core PUBLIC EATS_ENABLE_WEBGL2)
target_link_libraries(solengine_core PUBLIC eats_script xmp_lite_static)
if(SOLENGINE_ENABLE_TTS AND TARGET kanti_tts_static)
    target_link_libraries(solengine_core PRIVATE kanti_tts_static)
    target_compile_definitions(solengine_core PUBLIC SOLENGINE_ENABLE_TTS=1)
endif()

# 3. EatsTextures Procedural Synthesis Core
add_library(eats_proctex_core STATIC ${SOLENGINE_PROCTEX_SOURCES})
target_include_directories(eats_proctex_core PUBLIC
    ${SOLENGINE_ROOT}/include
    ${SOLENGINE_ROOT}/third_party/stb
)
target_link_libraries(eats_proctex_core PUBLIC eats_script)

# 4. SolEngine Procedural Table Renderer Library
add_library(solengine_render STATIC ${SOLENGINE_RENDER_SOURCES})
target_include_directories(solengine_render PUBLIC
    ${SOLENGINE_ROOT}/include
    ${SOLENGINE_ROOT}/third_party/stb
    ${SOLENGINE_ROOT}/third_party/glfw/deps
)
target_link_libraries(solengine_render PUBLIC solengine_core eats_proctex_core)

# 5. Main SolEngine WebAssembly & WebGL2 Application
add_executable(solengine_webgl ${SOLENGINE_ROOT}/src/main.cpp)
target_compile_options(solengine_webgl PRIVATE -O3 -fwasm-exceptions -flto)
target_compile_definitions(solengine_webgl PRIVATE NDEBUG EATS_ENABLE_WEBGL2)
target_link_libraries(solengine_webgl PRIVATE solengine_render)

# Auto-discover all *.eats assets across content directories for Emscripten preloading.
set(SOLENGINE_ASSET_DIRS decks themes card_backs postfx games sounds ambience presets music)
set(SOLENGINE_PRELOAD_DEPS "")
set(SOLENGINE_PRELOAD_FLAGS "")
set(SOLENGINE_TOTAL_ASSET_BYTES 0)

foreach(_asset_dir IN LISTS SOLENGINE_ASSET_DIRS)
    file(GLOB _dir_eats CONFIGURE_DEPENDS "${SOLENGINE_ROOT}/${_asset_dir}/*.eats")
    list(SORT _dir_eats)
    list(LENGTH _dir_eats _dir_count)
    set(_dir_bytes 0)
    foreach(_eats_file IN LISTS _dir_eats)
        get_filename_component(_eats_name "${_eats_file}" NAME)
        # Exclude binary-embedded sol_classic.eats from web preload.
        if(_asset_dir STREQUAL "decks" AND _eats_name STREQUAL "sol_classic.eats")
            continue()
        endif()
        file(SIZE "${_eats_file}" _file_bytes)
        math(EXPR _dir_bytes "${_dir_bytes} + ${_file_bytes}")
        list(APPEND SOLENGINE_PRELOAD_DEPS "${_eats_file}")
        list(APPEND SOLENGINE_PRELOAD_FLAGS "--preload-file \"${_eats_file}@/${_asset_dir}/${_eats_name}\"")
    endforeach()
    math(EXPR SOLENGINE_TOTAL_ASSET_BYTES "${SOLENGINE_TOTAL_ASSET_BYTES} + ${_dir_bytes}")
    math(EXPR _dir_kib "${_dir_bytes} / 1024")
    message(STATUS "[SolEngine WebGL2 Assets] /${_asset_dir}: ${_dir_count} .eats file(s), ${_dir_kib} KiB (${_dir_bytes} bytes)")
endforeach()

# Preload lightweight Tier 1 UI catalogs (locales/<lang>.json) into /locales/ (exclude games.*.json for fast startup)
file(GLOB _locale_files CONFIGURE_DEPENDS "${SOLENGINE_ROOT}/locales/*.json")
list(SORT _locale_files)
foreach(_loc_file IN LISTS _locale_files)
    get_filename_component(_loc_name "${_loc_file}" NAME)
    if(_loc_name MATCHES "^games\\.")
        continue()
    endif()
    file(SIZE "${_loc_file}" _loc_bytes)
    math(EXPR SOLENGINE_TOTAL_ASSET_BYTES "${SOLENGINE_TOTAL_ASSET_BYTES} + ${_loc_bytes}")
    list(APPEND SOLENGINE_PRELOAD_DEPS "${_loc_file}")
    list(APPEND SOLENGINE_PRELOAD_FLAGS "--preload-file \"${_loc_file}@/locales/${_loc_name}\"")
endforeach()

math(EXPR _total_kib "${SOLENGINE_TOTAL_ASSET_BYTES} / 1024")
list(LENGTH SOLENGINE_PRELOAD_DEPS _total_count)
message(STATUS "[SolEngine WebGL2 Assets] Total preloaded into solengine.data: ${_total_count} .eats file(s), ${_total_kib} KiB (${SOLENGINE_TOTAL_ASSET_BYTES} bytes)")
string(JOIN "\n" SOLENGINE_PRELOAD_FLAGS_RSP ${SOLENGINE_PRELOAD_FLAGS})
set(SOLENGINE_PRELOAD_RSP_FILE "${CMAKE_BINARY_DIR}/preload_assets.rsp")
file(WRITE "${SOLENGINE_PRELOAD_RSP_FILE}" "${SOLENGINE_PRELOAD_FLAGS_RSP}\n")

set_target_properties(solengine_webgl PROPERTIES
    OUTPUT_NAME "solengine"
    SUFFIX ".html"
    LINK_FLAGS "-O3 -flto -fwasm-exceptions -sUSE_WEBGL2=1 -sFULL_ES3=1 -sUSE_GLFW=3 -sNO_EXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=2097152 -sINITIAL_MEMORY=67108864 -sEXPORTED_FUNCTIONS=${SOLENGINE_WEB_EXPORTED_FUNCTIONS} -sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','FS'] @\"${SOLENGINE_PRELOAD_RSP_FILE}\" --shell-file \"${CMAKE_CURRENT_SOURCE_DIR}/index.html\""
    LINK_DEPENDS "${SOLENGINE_PRELOAD_DEPS};${SOLENGINE_PRELOAD_RSP_FILE};${CMAKE_CURRENT_SOURCE_DIR}/index.html"
)

add_custom_command(TARGET solengine_webgl POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_BINARY_DIR}/solengine.html"
        "${CMAKE_BINARY_DIR}/index.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/manifest.json"
        "${CMAKE_BINARY_DIR}/manifest.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/app_icon.png"
        "${CMAKE_BINARY_DIR}/app_icon.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/favicon.ico"
        "${CMAKE_BINARY_DIR}/favicon.ico"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/icon-192.png"
        "${CMAKE_BINARY_DIR}/icon-192.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/icon-512.png"
        "${CMAKE_BINARY_DIR}/icon-512.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/icon-192-maskable.png"
        "${CMAKE_BINARY_DIR}/icon-192-maskable.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/icon-512-maskable.png"
        "${CMAKE_BINARY_DIR}/icon-512-maskable.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/apple-touch-icon.png"
        "${CMAKE_BINARY_DIR}/apple-touch-icon.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${SOLENGINE_ROOT}/web/solengine_logo.svg"
        "${CMAKE_BINARY_DIR}/solengine_logo.svg"
    COMMENT "Copying PWA manifest, icons, and index.html to WebGL2 output root"
)
