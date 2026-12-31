# Character assets

The full character asset directory is `native/plugins/companion-parts/characters/aegis/`. The same assets are staged under `dist/Aegis-V6.8.1/plugins/companion-parts/characters/aegis/` for installation.

* `aegis.costume` is the caped mesh.
* `aegislite.costume` is the cape-free mesh.
* `pictures/*.ttpf` are the texture packages for the player and alternate suit palettes.
* `shapes/*.shape` contain the supplied shape data.
* `character.txt` maps costume variants, texture identities, material strengths, and character pieces.

## Editable mesh format

The runtime parser and material-coordinate adjustment are in `native/source/framework/costume.h`. The file format is little-endian.

| Record | Layout |
| --- | --- |
| Header, 16 bytes | `MCC1`, uint32 bone count, uint32 vertex count, uint32 triangle count |
| Bone, 24 bytes | uint32 ID, int32 parent, int32 ancestor, three float32 coordinates |
| Vertex, 80 bytes | 12 float32 values, eight uint16 bone indices, eight uint8 weights, four uint8 flags, two uint16 fields |
| Triangle, 6 bytes | three uint16 vertex indices |

The vertex float values hold position, normal, tangent, UV, and sway. Field definitions and validation rules are documented in the `CosVert` declaration and `costumeFile` implementation. Weights sum to 255. Triangle vertices share a sheet and kind. Preserve bone ordering, triangle bounds, and material group consistency when editing.

V6.8.1 adjusts the shoulders and shoe UV footprints at load time for the two player variants. The original texture packages remain present. To change the resulting colors, edit the targeted UV mapping in `costumeFile` or the relevant texture atlas.

Run `build/fitcheck.cmd`, `build/formationcheck.cmd`, and `python build/material681.py` after asset changes. The material-coordinate test intentionally checks the V6.8.1 gold/crimson mapping. Update its expected behavior if your contribution deliberately changes those materials.

All assets are present as files in the repository. They are not Git LFS pointers.
