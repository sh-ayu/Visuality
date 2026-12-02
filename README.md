# Visuality for LeviMC

[日本語](README.ja.md)

![Visuality icon](assets/icon.png)

A faithful client-side Minecraft Bedrock (LeviLamina Client) port of [Visuality](https://modrinth.com/mod/visuality) by Alexey Belyaev (MIT License).

Visuality adds small cosmetic particle details to your world: amethyst crystal sparkles, ore sparkles, golden and diamond armor sparkles, mob hit particles (bones, wither bones, feathers, emeralds), slime landing blobs, charged creeper electrical sparks, soul particles, and rain water circles.

Everything runs on your client with the original MIT-licensed pixel-art sprites embedded directly in the mod. No resource pack is required, no blocks or items are added, and nothing is sent to the server.

## Compatibility and installation

Built for Minecraft Bedrock for Windows x64 **1.26.60.5** with **LeviLamina Client 26.60.\*** (`26.60.10` SDK).

- **LeviLauncher:** use [Install Visuality](levilauncher://install/github.com/sh-ayu/Visuality?version=1.0.0) once published, or search `Visuality` in LeviLauncher's mod browser.
- **Manual install:** download `Visuality-client-windows-x64.zip` from [Releases](https://github.com/sh-ayu/Visuality/releases), extract the `Visuality` folder into your instance's `mods` folder, and start the game.

## Effects

| Effect | When it appears |
| --- | --- |
| Crystal sparkles | Around amethyst clusters. |
| Shiny blocks | On exposed faces of gold, diamond, and emerald ores (customizable via block IDs or ore tags). |
| Shiny armor | Around mobs and third-person players wearing golden or diamond armor (hidden in first person). |
| Hit particles | When hitting configured mobs: bones (skeletons, strays, skeleton horses), wither bones (wither skeletons), feathers (chickens, with climate variant support), emeralds (villagers). |
| Slime blobs | Sized droplets when slimes land on the ground (small, medium, big; tint color configurable). |
| Charged creeper sparks | Blinking electrical sparks around charged creepers. |
| Soul particles | Rising souls above soul sand / soul soil, and trailing behind sprinting mobs and players on them. |
| Water circles | Expanding ripples on full Overworld water blocks during rain, optionally tinted by biome water color. |

## Configuration

Visuality creates `mods/Visuality/config/config.json` on first load. Changes are picked up automatically within about two seconds without restarting the game. If [ModMenuBE](https://github.com/AFAlimru/ModMenuBE) is installed, toggle and slider options are available in-game.

| Key | Default | Description |
| --- | --- | --- |
| `enabled` | `true` | Master toggle for all effects. |
| `density` | `1.0` | Spawn frequency multiplier (`0` to `4`). |
| `maxParticles` | `800` | Active particle cap (`50` to `4000`). |
| `blockRadius` | `16` | Block search radius (`4` to `32`). |
| `sparkleEnabled` | `true` | Amethyst cluster sparkles. |
| `shinyBlocksEnabled` | `true` | Ore block sparkles. |
| `shinyArmorEnabled` | `true` | Golden/diamond armor sparkles. |
| `hitParticlesEnabled` | `true` | Mob hit particles. |
| `slimeEnabled` | `true` | Slime landing blobs. |
| `slimeColor` | `"#88FF79"` | Hex tint color for slime blobs. |
| `chargeEnabled` | `true` | Charged creeper sparks. |
| `soulEnabled` | `true` | Soul sand / soul soil particles. |
| `waterCirclesEnabled` | `true` | Rain ripples on water surfaces. |
| `waterCirclesColored` | `true` | Tint water circles with the biome's water color. |
| `waterCirclesDensity` | `10` | Rain ripple spawn density (`0` to `30`). |
| `waterCirclesRadius` | `16` | Rain ripple search radius (`4` to `32`). |
| `hitParticleEntries` | *(default list)* | `"entity_id/visuality:particle"` mappings. |
| `shinyArmorEntries` | *(default list)* | Armor item IDs that emit sparkles. |
| `shinyBlockEntries` | *(default list)* | Block IDs or `#minecraft:*_ores` tags that emit sparkles. |
| `debug` | `false` | Logs active particle and source counts every 5 seconds. |

## Building from source

Requires Windows x64, [xmake](https://xmake.io/) 3.0+, Visual Studio Build Tools, and `clang-cl`.

```bat
xmake f -m release --with_mod=y -y
xmake build visuality_tests
xmake run visuality_tests
xmake build Visuality
python scripts/package.py
```

If particle PNGs in `assets/particles/` are modified, regenerate the embedded atlas before building:

```bat
python scripts/gen_atlas.py
```

## License and credits

- Original Java Edition mod [Visuality](https://github.com/PinkGoosik/visuality) and its particle textures/icon: Copyright (c) 2021 Alexey Belyaev, [MIT License](LICENSE).
- Bedrock / LeviLamina port: Copyright (c) 2026 sh-ayu, [MIT License](LICENSE).
- See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for SDK and library notices.
