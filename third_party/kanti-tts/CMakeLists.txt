# Minimal CMake wrapper for vendored Kanti Tiny offline TTS (Apache-2.0).
# Compiles only engine/kt.c and engine/g2p.c into kanti_tts_static.
# To remove Kanti TTS completely, delete third_party/kanti-tts/ and set SOLENGINE_ENABLE_TTS=OFF.

add_library(kanti_tts_static STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/kt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/g2p.c
)

set_target_properties(kanti_tts_static PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

target_include_directories(kanti_tts_static PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine
)

target_compile_definitions(kanti_tts_static PRIVATE
    KT_WEIGHTS="kt_weights.h"
)

if(MSVC)
    # Match upstream -ffp-contract=off (/fp:precise), shim GCC __attribute__ for MSVC, and silence warnings
    target_compile_options(kanti_tts_static PRIVATE /O2 /fp:precise /W0 "/FI${CMAKE_CURRENT_SOURCE_DIR}/msvc_compat.h")
else()
    target_compile_options(kanti_tts_static PRIVATE -O3 -ffp-contract=off -w)
endif()
