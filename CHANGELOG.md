# Changelog

All notable changes to this project will be documented in this file.

## [1.0.1] - 2026-12-14

### Fixed

- Fix `lip install`: depend on `github.com/LiteLDev/LeviLamina` with a version range instead of the removed `#client` variant / an exact version. No code changes; the DLL is the same as in v1.0.0.

## [1.0.0] - 2026-12-07

### Added
- Faithful client-side Bedrock (LeviLamina Client 26.60.*) port of Visuality by Alexey Belyaev (MIT).
- Embedded original MIT-licensed Visuality pixel-art particle sprites (45 frames packed into a 256x128 RGBA atlas, no resource pack required).
- All 8 Visuality cosmetic effects:
  - Crystal sparkles around amethyst clusters
  - Shiny block sparkles on exposed ore faces (gold, diamond, emerald by default; customizable via config and ore tags)
  - Shiny armor sparkles on mobs and third-person players wearing golden/diamond armor
  - Mob hit particles (bones from skeletons/strays/skeleton horses, wither bones from wither skeletons, feathers from chickens with climate variant support, emeralds from villagers)
  - Slime landing blobs in 3 size tiers with configurable tint color
  - Charged creeper electrical sparks with authentic blinking animation
  - Soul particles above soul sand / soul soil and when sprinting over them
  - Rain water circles on full Overworld water blocks with optional biome water color tint
- Live-reloading `config/config.json` and full ModMenuBE integration (English & Japanese).
