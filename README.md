# Riptide Aegis

An editable GTA VI story-mode superhero mod, released here as **V6.8.1**. Includes the Aegis character meshes, textures, cape simulation, flight and combat code, and a complete VODKA installation package.

## Download and install

Download **Aegis-V6.8.1-full.zip** from this repository's Releases page. This is the complete package, including the character assets and default Riptide resources.

1. Close the game and VODKA launcher.
2. Back up any existing files that will be replaced.
3. Extract the ZIP directly into your VODKA launcher directory, merging `mods`, `plugins`, and `scripts`.
4. Start the game and open Riptide. Select the Aegis outfit through its existing outfit controls.

The archive contains these top-level folders, without an extra enclosing project directory.

```text
mods/Riptide.asi
mods/Riptide/                           default menu resources
plugins/AegisWardrobe.asi
plugins/CompanionParts.asi
plugins/companion-parts/characters/aegis/ meshes, textures, character definitions
scripts/aegis_visor56.luau
```

Requires an existing compatible VODKA installation with ViceHook and VISE. Game build 1.0.2.1 is the target. The release does not redistribute the game, launcher, or loaders. Existing Riptide settings are preserved by the packaged defaults, which do not include a personalized `settings.ini`.

## V6.8.1 changes

* Reduced population scanning during R carry. Nearby contacts are checked once per rendered frame, with bounded candidate lists.
* Added contact handling during approach, pickup, hovering, and repeated collisions. Bystanders and movable vehicles receive an outward/upward impulse.
* Kept the carried actor positioned when a pose measurement is temporarily unavailable.
* Reworked high-speed carry ground impacts into a braced, bent-knee press, held for approximately 0.86 seconds before flight resumes.
* Reused the chest emblem's gold material for the player suit's shoulders and the shin leather's dark crimson material for the shoes.
* Retained V6.8's movement-driven cape response.

## Controls

The actual menu key follows your existing Riptide settings. Default VODKA mappings can differ from personalized installations.

| Action | Input |
| --- | --- |
| Grab or release a pedestrian during flight | R |
| Accelerate while carrying | Hold Shift |
| Increase speed gear | E |
| Carry ground impact | Descend into suitable ground with total speed at least 28 m/s and downward speed at least 22 m/s |

Ground impact is excluded while charging a throw, over water, against walls, or during low-speed contact. Other installed mods may reserve the same controls.

## Source layout

| Path | Contents |
| --- | --- |
| `src/` | Riptide, flight, carry, combat, pose, and effects sources |
| `native/source/framework/` | CompanionParts source and costume/cape rendering |
| `native/plugins/companion-parts/characters/aegis/` | Editable meshes, texture packages, character definitions |
| `build/AegisWardrobe.cpp` | Wardrobe bridge source |
| `data/` | Default Riptide menu resources |
| `sdk/vicehook/` | Bundled SDK headers and export definition |
| `build/` | Build helpers and offline checks |
| `tools/` | Portable build environment and release packaging |
| `dist/Aegis-V6.8.1/` | Ready-to-copy complete installation tree |
| `docs/` | Building, assets, and verification notes |

## Build and modify

Install Visual Studio 2022 or newer with Desktop development with C++ and the Windows SDK. From an x64 developer command prompt, run the following in the repository root.

```bat
build.bat
build\framework.cmd
build\wardrobe.cmd
python tools\package_release.py --use-built
```

Python 3 is required for the packaging script and Python-driven offline checks. No Python packages are needed for normal packaging. See [building](docs/BUILDING.md) and [character assets](docs/ASSETS.md).

To package the checked-in V6.8.1 installation tree without rebuilding, run `python tools/package_release.py`.

## Verification

V6.8.1 passed release compilation and offline checks for carry contacts, cancellation, pose geometry, impact gating, shockwaves, cape behavior, suit rendering, and material coordinates. These are simulations and static checks. They do not establish an in-game frame-rate improvement or guarantee interoperability with every trainer. See [verification](docs/VERIFICATION.md).

## Licensing and attribution

This is a mixed-license source distribution. Riptide includes MIT-licensed Kerosene code by ACDevkit and contributors. CompanionParts and its framework/add-on source are GPL-3.0-or-later. Original license and attribution notices are retained. See [license scope and credits](LICENSES.md) before redistributing a modified build. This fan project is unaffiliated with Rockstar Games or Take-Two Interactive.

Fork the repository, make changes on a branch, and submit a pull request. Include the affected feature, reproduction steps, and the checks you ran. Character model and texture contributions are welcome.
