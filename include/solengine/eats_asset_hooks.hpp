#ifndef SOLENGINE_EATS_ASSET_HOOKS_HPP
#define SOLENGINE_EATS_ASSET_HOOKS_HPP

namespace solengine {

/// Registers render/audio/preset .eats package hooks (define_theme, define_deck,
/// define_ambience, define_sound_pack, define_postfx, define_preset, define_music,
/// define_playlist) with EatsPackageLoader. Idempotent.
void registerRenderEatsAssetHooks();

} // namespace solengine

#endif // SOLENGINE_EATS_ASSET_HOOKS_HPP
