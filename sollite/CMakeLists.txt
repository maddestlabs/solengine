cmake_minimum_required(VERSION 3.20)
project(sollite VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "SolLite is a specialized WebAssembly target. Configure with: emcmake cmake -S sollite -B build-sollite -G Ninja")
endif()

set(SOLENGINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(SOLENGINE_SRC_ROOT "${SOLENGINE_ROOT}")

# Pure-CPU Eatscript + Solitaire Game sources (zero GPU, audio, proctex, or UI).
set(SOLLITE_EATS_SCRIPT_SOURCES
    ${SOLENGINE_SRC_ROOT}/src/eatscript/lexer.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/parser.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/vm.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/transpiler.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/evaluator.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/host_abi.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/stdlib.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/dispatch_scanner.cpp
)

set(SOLLITE_GAME_SOURCES
    ${SOLENGINE_SRC_ROOT}/src/game/solitaire_board.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/solitaire_solver.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/solver/solver_scripted.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/solver/solver_archetypes.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/solver/solver_specialized.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/script_rule_engine.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/game_definition.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/eats_package_loader.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/campaign_store.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/session_manager.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/stats_manager.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/card_layout_codec.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/replay_track.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/walkthrough_builder.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/auto_play_controller.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/command_registry.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/i18n.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/move_command_parser.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/victory_anim_registry.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/base64.cpp
)

add_compile_options(-Wall -Wextra -Oz -fwasm-exceptions -flto)
add_compile_definitions(NDEBUG NOMINMAX WIN32_LEAN_AND_MEAN SOLLITE_WASM=1)

add_library(sollite_core STATIC
    ${SOLLITE_EATS_SCRIPT_SOURCES}
    ${SOLLITE_GAME_SOURCES}
)
target_include_directories(sollite_core PUBLIC
    ${SOLENGINE_ROOT}/include
)

add_executable(sollite
    ${CMAKE_CURRENT_SOURCE_DIR}/sollite_bridge.cpp
)
target_link_libraries(sollite PRIVATE sollite_core)

set(SOLLITE_EXPORTS
    "['_sollite_init','_sollite_load_eats','_sollite_new_deal','_sollite_restart_deal','_sollite_get_game_demo_seed','_sollite_get_game_demo_seed_at','_sollite_demo_step','_sollite_set_viewport','_sollite_tick','_sollite_pack_frame','_sollite_frame_ptr','_sollite_frame_len','_sollite_get_hud_json','_sollite_get_doc_json','_sollite_hit_test','_sollite_can_pick','_sollite_can_drop','_sollite_find_drop_pile','_sollite_execute_move','_sollite_execute_card_target','_sollite_smart_move','_sollite_click_stock','_sollite_undo','_sollite_redo','_sollite_hint','_sollite_clear_hint','_sollite_step_auto_finish','_sollite_invoke_action','_sollite_consume_sounds','_sollite_sound_ptr','_sollite_is_card_blocked','_sollite_get_last_error','_malloc','_free']"
)

set_target_properties(sollite PROPERTIES
    OUTPUT_NAME "sollite"
    SUFFIX ".js"
    LINK_FLAGS "-Oz -flto -fwasm-exceptions -sMODULARIZE=1 -sEXPORT_NAME=createSolLite -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=16777216 -sSTACK_SIZE=1048576 -sNO_EXIT_RUNTIME=1 -sFILESYSTEM=0 -sENVIRONMENT=web,worker -sEXPORTED_FUNCTIONS=${SOLLITE_EXPORTS} -sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString','stringToUTF8','lengthBytesUTF8','HEAPF32','HEAPU8']"
)
