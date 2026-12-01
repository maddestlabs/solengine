cmake_minimum_required(VERSION 3.20)
project(libxmplite VERSION 4.7.4 LANGUAGES C)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/libxmp-sources.cmake)

add_library(xmp_lite_static STATIC ${LIBXMP_SRC_LIST})
set_target_properties(xmp_lite_static PROPERTIES C_STANDARD 99)

target_compile_definitions(xmp_lite_static
    PRIVATE
        LIBXMP_CORE_PLAYER
        $<$<BOOL:${MSVC}>:_USE_MATH_DEFINES>
        $<$<BOOL:${MSVC}>:_CRT_SECURE_NO_WARNINGS>
        $<$<NOT:$<BOOL:${MSVC}>>:_REENTRANT>
        HAVE_POWF=1
    PUBLIC
        LIBXMP_STATIC
)

if(MSVC)
    target_compile_options(xmp_lite_static PRIVATE /W0)
else()
    target_compile_options(xmp_lite_static PRIVATE -w)
endif()

target_include_directories(xmp_lite_static PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include/libxmp-lite"
)

if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
    target_link_libraries(xmp_lite_static PUBLIC m)
endif()
