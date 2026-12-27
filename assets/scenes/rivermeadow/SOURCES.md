# Rivermeadow Village — asset provenance

## Imported assets

Both packs were downloaded from Kenney's official website on 2026-12-11.
Only the source OBJ/MTL files used by the composition, their required texture,
and the original license files are retained. No third-party executable or code
is included.

| Pack | Creator | License | Official source |
| --- | --- | --- | --- |
| Fantasy Town Kit 2.0 | Kenney | CC0 1.0 | https://kenney.nl/assets/fantasy-town-kit |
| Nature Kit 2.1 | Kenney | CC0 1.0 | https://kenney.nl/assets/nature-kit |

Original licenses:

- `source/fantasy-town-kit/License.txt`
- `source/nature-kit/License.txt`
- License definition: https://creativecommons.org/publicdomain/zero/1.0/

Fantasy Town Kit provides modular walls, doors, shutters, roof slopes, chimneys,
windmill blades, fences, carts and benches. Nature Kit provides trees, rocks,
grasses, flowers and wheat. Source filenames and placement counts are recorded
in `manifest.json`. Texture UVs and imported surface normals are preserved.

## Project-authored composition

`tools/build_rivermeadow.py` assembles the village and writes the committed
OBJ/MTL/YAML scene. It generates the rolling terrain, riverbed and river surface,
paths, timber bridge, mill tower, distant ridges and deterministic placement of
the imported models. Imported Nature Kit materials are remapped to a natural
green / brown / stone palette in the generated MTL; original source MTL files
are retained unchanged. The random seed is `20261211`.

The sky, clouds, sun, atmospheric fog, basic lighting, shadow sampling and water
surface appearance are implemented by project-authored GLSL in
`src/VCX/Labs/6-NPRScene/shaders/`. This is the shared base environment for later
NPR styles; artist-inspired style passes have not been implemented yet.

The generated scene is a derivative composition containing CC0 asset geometry;
the original CC0 notices remain with the source assets. See the repository
`LICENSE` for the code framework's license.

## Regeneration

From the project root:

```powershell
python tools/build_rivermeadow.py
xmake build lab6
```

Python uses only its standard library. The application itself reads the generated
assets directly and requires neither Python nor network access.
