# Shared source lists for SolEngine targets (native, WebGPU, and WebGL2).
# Included by both root CMakeLists.txt and web-webgl/CMakeLists.txt so new
# translation units and web exports never drift out of sync between backends.

if(NOT DEFINED SOLENGINE_SRC_ROOT)
    get_filename_component(SOLENGINE_SRC_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()

set(SOLENGINE_EATS_SCRIPT_SOURCES
    ${SOLENGINE_SRC_ROOT}/src/eatscript/lexer.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/parser.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/vm.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/wgsl_transpiler.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/transpiler.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/evaluator.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/host_abi.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/stdlib.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/repl.cpp
    ${SOLENGINE_SRC_ROOT}/src/eatscript/dispatch_scanner.cpp
)

set(SOLENGINE_GAME_SOURCES
    ${SOLENGINE_SRC_ROOT}/src/game/solitaire_board.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/solitaire_solver.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/solver/solver_scripted.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/solver/solver_archetypes.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/solver/solver_specialized.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/script_rule_engine.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/game_definition.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/eats_package_loader.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/victory_anim_registry.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/victory_script_runtime.cpp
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
    ${SOLENGINE_SRC_ROOT}/src/ui/base64.cpp
)

set(SOLENGINE_AUDIO_SOURCES
    ${SOLENGINE_SRC_ROOT}/src/audio/audio_foley.cpp
    ${SOLENGINE_SRC_ROOT}/src/audio/sound_registry.cpp
    ${SOLENGINE_SRC_ROOT}/src/audio/tts_narrator.cpp
)

set(SOLENGINE_CORE_SOURCES
    ${SOLENGINE_SRC_ROOT}/src/ui/batch_renderer_2d.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/vector_path.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/theme.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/glyph/vector_font.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/glyph/glyph_packs.cpp
    ${SOLENGINE_SRC_ROOT}/third_party/stb/stb_image.c
)

set(SOLENGINE_PROCTEX_SOURCES
    ${SOLENGINE_SRC_ROOT}/src/proctex/field_ops.cpp
    ${SOLENGINE_SRC_ROOT}/src/proctex/proctex_runtime.cpp
    ${SOLENGINE_SRC_ROOT}/src/proctex/png_io.cpp
)

set(SOLENGINE_RENDER_SOURCES
    ${SOLENGINE_SRC_ROOT}/src/render/table_renderer.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/dynamic_light.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/card_texture_cache.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/lowpoly_deck_generator.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/card_canvas.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/vector_binary.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/card_back.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/procedural_background.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/postfx_system.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/proctex_api.cpp
    ${SOLENGINE_SRC_ROOT}/src/render/eats_asset_hooks.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/settings_manager.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/setting_registry.cpp
    ${SOLENGINE_SRC_ROOT}/src/game/gist_loader.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/vector_icon_renderer.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/settings_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/option_list_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/preset_manager_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/seed_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/chart_widgets.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/stats_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/gist_import_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/loading_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/live_demo_stage.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/onscreen_keypad.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/text_edit_state.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/game_browser_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/command_palette_dialog.cpp
    ${SOLENGINE_SRC_ROOT}/src/ui/clockwork_theme.cpp
)

set(SOLENGINE_WEB_EXPORTED_FUNCTIONS
    "['_main','_solengine_load_file_from_web','_solengine_load_game_from_web','_solengine_apply_web_launch_params','_solengine_set_search_query','_solengine_set_gist_input','_solengine_on_web_gist_result','_solengine_on_web_resize','_solengine_register_remote_music','_solengine_load_music_from_web','_solengine_on_web_stats_loaded','_solengine_import_stats_json']"
)
