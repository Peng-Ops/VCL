# Lab 6 gallery sources

## Mint (CC0 1.0)

The 13 downloadable AI-generated models are listed in [the manifest](detail/manifest.json)
with their source pages, SHA-256 hashes of the original GLBs and triangle counts.
The importer exports local OBJ geometry, base color and normal textures.

| Location | Models and adaptations |
| --- | --- |
| Golden Fields | Dutch Wooden Windmill with animated sails, Medieval House, Cypress Tree |
| Sakura Shrine | Shinto Shrine, Wooden Garden Bridge, Cherry Blossom Tree |
| White Cliffs | Red Lighthouse, Granite Cliff Rock, Medieval House |
| Starry Village | White Wooden Chapel, Stone Arch Bridge, Medieval House |
| Autumn Railway | Pine Tree |

The Mountain Valley Landscape and Charles Bridge models remain in the asset
inventory. The current ridges and the railway viaduct are generated in C++.

## Poly Haven (CC0 1.0)

The [Coastal Cliff 01 scan](detail/coastal-cliff-01/SOURCES.md) supplies
geometry, albedo, tangent-space normals and packed ambient occlusion, roughness
and metallic channels. White Cliffs bends it along the bank, clips submerged
triangles and adds a lighter chalk tint. The original conversion script is
`tools/import_polyhaven.py`.

## Kenney Train Kit 1.1 (CC0)

- https://kenney.nl/assets/train-kit
- https://opengameart.org/content/train-kit
- Both archives downloaded on 2026-12-12 have SHA256
  CF50D77E8CBACBF38DD50826D4BCE5392DB8E4F67373D3C4E583B0ED0E474475.
- Selected originals in train-kit/ include the locomotive, passenger coach,
  detailed track, OBJ materials, palette and License.txt.
- The scene scales and rotates the models, repeats the track and coach,
  recolors selected panels and animates the train.

## Kenney Nature Kit and Fantasy Town Kit (CC0)

Shared originals and license files live under ../rivermeadow/source/.
See ../rivermeadow/SOURCES.md. Gallery placements use these models for
rocks, fencing, a cart, walls, doors, window shutters, roofs and chimneys.
The gallery generates wheat, meadow flowers and most tree crowns locally. Colors are adjusted per location.
All geometry is loaded locally.

## Kenney Pirate Kit 2.1 (CC0)

https://kenney.nl/assets/pirate-kit

The selected ship and tower modules, palette and License.txt are in pirate-kit/.
The ships remain in White Cliffs. The original tower modules are retained
as legacy assets. The current lighthouse uses the Mint model.

## Torii Gate by Quaternius (CC0)

https://poly.pizza/m/7SyXZ62xR5

Converted the GLB to quaternius/torii.obj, torii.mtl and atlas.png. Applied
the node scale and converted the UV origin. The current approach uses three gates.
The gate uses vermilion posts and dark trim in the gallery.
