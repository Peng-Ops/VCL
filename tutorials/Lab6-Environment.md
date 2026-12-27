# Lab 6 – Landscape Gallery

See the [quick start](../README.md) for the build, controls and test commands.
The sidebar selects a location, four camera presets and a style. The gallery
reuses the scene uploader and the common ImGui UI. A single worker prepares
mesh and texture data when selecting another location. The GL thread uploads
the result, selects the first camera and resets time, fog and shadow history.
Batch exports load each scene synchronously.

| CLI index | Location | Main features |
| --- | --- | --- |
| 1 | Golden Fields | Rotating windmill, wheat, cypress lane and farms |
| 2 | Sakura Shrine | Torii, lanterns, stepped approach and stream |
| 3 | White Cliffs | Red lighthouse, granite cliffs and sailboats |
| 4 | Starry Village | Moon, stars, chapel, glowing windows and footbridge |
| 5 | Autumn Railway | Locomotive with steam, falling leaves and a five-span stone viaduct |
| 6 | Rivermeadow | Imported village, new market stalls, pasture fences and riverside paths |

The first five scenes share an indexed height field. All six have a separate
ring mesh for the ridgeline. Detailed models keep UVs and normals and batch
by material. Surface tangents come from screen derivatives. Flat models use
one batch with a 24-bit RGB integer stored exactly in a float. A flat vertex
output carries the color and the face tag to the fragment shader. The
ground, foliage, grass and petals use distinct types so only their intended
shaders modify them. Camera presets live in `Locations.h`.

All runtime assets are local. See `assets/scenes/gallery/SOURCES.md` for
credits and `assets/scenes/gallery/detail/manifest.json` for source URLs,
original GLB hashes and triangle counts. To rebuild the detailed assets,
place the original GLBs named after their URL slugs in one directory and run
`python tools/import_gallery.py PATH_TO_GLB_DIRECTORY` from the project root.

Location 6 uses the existing OBJ assets described below.

## Rendering styles

Use **Style** to switch modes without changing the camera or resetting the scene.
Interactive runs start in Van Gogh mode. **Original** displays the base renderer.
Each style retains its own controls across scene changes. A mix of zero bypasses
the style entirely.

### Van Gogh

**Brush size** controls the stroke footprint relative to
viewport height. **Paint mix** controls the blend. Zero bypasses the entire style pipeline.

The sky shader warps viewing directions into cloud bands and stellar halos.
After MSAA resolve, both painterly modes use `flow.frag` at half resolution.
It estimates the RGB structure tensor from four central-difference texture reads. RG stores
the double-angle tangent, B the coherence and A the local edge strength.
Double angles let opposite directions interpolate without cancellation.

`vangogh.frag` estimates curvature from the tangent at the stroke center and
a midpoint along the stroke. It first lays down broad marks, then applies
shorter strokes where color residuals or edge strength are high. This is a
two-scale screen-space approximation to [Hertzmann's multiscale painting](https://mrl.cs.nyu.edu/publications/painterly98/).
Stroke length increases in coherent regions and shortens around directional
changes. Strokes can still slide during camera motion.

### Oil Painting

**Brush size** sets the footprint of two layers of overlapping, opaque marks.
**Paint mix** blends the result with the scene. The half-resolution
`kuwahara.frag` creates an edge-aware underpainting using eight overlapping
sectors aligned to the local orientation field. Each sector uses two radial taps
plus the center and is downweighted when its color variance is high. `monet.frag` then
places longer, gently curved brush marks at two scales. Their colors are sampled
from the original image, with restrained pigment-temperature variation and
fine bristle ridges. Water receives shorter, more horizontal marks. The goal is
a general layered oil-paint treatment rather than a Monet-specific palette.
This is still a screen-space approximation, so strokes can shift during camera
movement.

### Cartoon

**Toon mix** controls the cel-shaded lighting, highlights, cloud bands and color
grading. **Outline** controls the strength of silhouette and crease lines. The surface shader
uses the scene's directional shadow visibility. Piecewise RGB ramps separate
foliage, blossoms, stone, wood, general surfaces and water. Detailed meshes
carry a batch tag. Flat kit pigments use color heuristics, so materials with
similar pigments may share a ramp.
The post-process combines resolved depth discontinuities and world normal
differences. Depth thresholds use screen derivatives for antialiasing, and
outlines fade with distance.

### Manga NPR + PBR

The surface pass combines material ramps with GGX highlights. The screen-space
pass uses four gray levels, diagonal hatching and ink from depth and normal
discontinuities. **Tone scale**, **Ink strength**, **Highlights** and
**Hatching** control the result. The mode skips bloom and temporal filtering
to keep thin lines crisp. It uses direct lighting without an environment probe.

### Command line

Capture and gallery commands default to the original renderer. Select a style
with `--original`, `--vangogh`, `--oil`, `--cartoon` or `--npr-pbr`.
Legacy flags `--monet` and `--genshin` select `--oil` and `--cartoon` respectively.

```powershell
xmake run lab6 --vangogh --scene 4 --view 1 --capture moonrise.png
xmake run lab6 --vangogh --gallery Gogh
xmake run lab6 --oil --scene 2 --view 2
xmake run lab6 --cartoon --scene 3 --view 1
xmake run lab6 --npr-pbr --scene 3 --view 1
```

## Build and run

From the repository root, use CMake 3.24+, a C++20 compiler, Python 3 and Ninja.
The first configure downloads dependencies with fixed hashes. The application
requires a desktop OpenGL 4.1 context, including for hidden-window exports.

```powershell
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --target lab6 --parallel
.\build\release\bin\lab6.exe
```

The Xmake target is still available via `xmake build lab6` and `xmake run lab6`.
The application, input and shaders live in `src/VCX/Labs/6-NPRScene/`.

## Controls

Click inside the scene to focus it before keyboard movement.

| Input | Action |
| --- | --- |
| W / A / S / D | Move horizontally |
| Q / E | Move down / up |
| Hold Shift | Move three times faster |
| Left mouse drag | Look around |
| Mouse wheel | Adjust field of view |
| R | Restore the selected camera preset |
| 1 / 2 / 3 / 4 | Select a camera preset |
| Space | Pause or resume animation |
| F1 | Hide or reveal the sidebar |

The initial render scale is 100% with MSAA off. Reflections, volumetric
clouds and directional shadows start enabled. Soft shadows are optional.
Movement is scaled by elapsed time and bounded to the scene footprint.
Height limits follow the terrain, pedestrian bridges and railway deck.
The eye can travel through the viaduct arches. Static paused views reuse the
last image until the camera, render size or settings change. **Save PNG**
appends a numeric suffix if the interactive export path already exists.

## Rivermeadow assets and layout

- Runtime scene: `assets/scenes/rivermeadow/landscape.yaml` and `landscape.obj`.
- Separate water geometry: `river.yaml` and `river.obj`.
- Composition generator: `tools/build_rivermeadow.py`.
- Imported asset licenses and exact sources: `assets/scenes/rivermeadow/SOURCES.md`.
- Imported source inventory and counts: `assets/scenes/rivermeadow/manifest.json`.

The village consists of nine modular buildings and a windmill on the west bank.
The curved river runs through the meadow. A raised timber bridge connects the
village lane with the east-bank path. Trees and flowers frame the foreground;
world-space ridges provide depth at the horizon.

The committed OBJ files are generated assets. To edit placement, edit the
generator and run it again. Retained CC0 source meshes make regeneration work
offline; the full asset downloads are not required.

## Lighting and motion

Expand **Light and atmosphere** for the controls shared by all styles.
The base renderer also supports ambient occlusion and bloom.

1. **Soft shadows** searches the 2048² directional shadow map for blockers,
   then scales a 16-tap disk filter by blocker separation. The default filter
   gathers four neighborhoods for a continuous 3×3 PCF footprint. Shadow maps
   update on scene or setting changes, and at up to 24 Hz for windmill and
   train movement or 6 Hz for the small boat displacement. The train emits
   depth-tested steam puffs positioned from the stack at their time of birth.
2. **Water reflections** renders the sky and land again at half width and
   height with the camera mirrored about the water plane. Fragments below
   the plane are clipped. The water shader distorts the image with its wave
   normal and increases reflection toward grazing angles. Golden Fields
   has no water. Underwater views fall back to the base surface shader.
3. **Volumetric clouds** integrates a moving 3D noise field in ten steps through
   a horizontal layer. A reusable 256² noise texture stores adjacent slices
   in RG and a separate water and terrain noise field in B. Sky shading runs
   after opaque objects so depth testing can skip occluded pixels. The sun direction affects density shading and
   the toon style quantizes the lighting. The night palette preserves stars.
4. The main pass writes color, normals and motion group tags alongside depth.
   **SSAO** reconstructs world positions from depth and estimates local
   occlusion with eight spiral samples before stroke filtering.
5. **Impasto** uses the curved strokes' coverage, cross-section and bristle
   ridges to build a height field. Screen derivatives give pigment normals
   for diffuse relief and narrow specular highlights.
6. **Temporal filter** computes motion vectors during reprojection using
   the previous view-projection matrix, inverse windmill rotation and train
   displacement. Sky reprojection ignores translation. Two history buffers
   alternate. Log-depth rejection and neighborhood color clipping limit
   ghosting. Water uses a shorter history. Changing scenes, presets, style
   or resolution resets history. Screen-space strokes can still slip during
   rapid motion or when surfaces become visible.
7. **Bloom** extracts highlights at quarter width and height, applies
   separable Gaussian blur and composites into the opaque output. The night
   threshold is lower to capture window lights. Set the slider to zero to
   skip highlight extraction and blur.

For lighter interactive rendering, reduce render scale or disable reflections
and volume clouds. Compare scene 3 view 2 for reflections, scene 4 view 2 for
bloom, scene 1 view 1 for brush relief and scene 5 view 1 for train motion.
Use interactive motion or `--benchmark` for temporal tests. Fixed-time exports
bypass temporal history so a gallery view and a single capture match.

## Research references

### Manga NPR + PBR direction

The manga mode pairs microfacet highlights with screen-space hatching and ink.
The hatching pattern is anchored to framebuffer pixels. The renderer uses
authored occlusion, roughness and metallic channels when present, with
neutral fallback values for untextured models.

Related foundations include the Cook–Torrance microfacet model and the
metallic-roughness workflow used by real-time PBR systems:

- Cook, R. L. and Torrance, K. E. “A Reflectance Model for Computer Graphics.”
  ACM Transactions on Graphics 1(1), 1982.
  [ACM Digital Library](https://dl.acm.org/doi/10.1145/357290.357293).
- Burley, B. “Physically-Based Shading at Disney.” SIGGRAPH 2012 course notes.
  [Course notes](https://disneyanimation.com/publications/physically-based-shading-at-disney/).
- Karis, B. “Real Shading in Unreal Engine 4.” SIGGRAPH 2013 course notes.
  [Notes](https://blog.selfshadow.com/publications/s2013-shading-course/karis/s2013_pbs_epic_notes_v2.pdf).
- The manga mode combines GGX distribution, Smith masking-shadowing and
  Schlick Fresnel from the Cook–Torrance family with screen-anchored hatching
  and screen-space ink contours. This combination is the project's art
  direction rather than a paper-defined universal blend formula.

### Painterly and oil-paint rendering

- Haeberli, P. E. “Paint by Numbers: Abstract Image Representations.” SIGGRAPH
  1990. [ACM Digital Library](https://dl.acm.org/doi/10.1145/97879.97902). A
  foundational image-space approach that places marks using image properties.
- Litwinowicz, P. “Processing Images and Video for an Impressionist Effect.”
  SIGGRAPH 1997. [ACM Digital Library](https://dl.acm.org/doi/10.1145/258734.258884).
  Useful background for spatially coherent marks and painterly video.
- Hertzmann, A. “Painterly Rendering with Curved Brush Strokes of Multiple
  Sizes.” SIGGRAPH 1998. [ACM Digital Library](https://dl.acm.org/doi/10.1145/280814.280951).
  Basis for the coarse-to-fine, curved-stroke interpretation in Van Gogh mode.
- Meier, B. J. “Painterly Rendering for Animation.” SIGGRAPH 1996.
  [ACM Digital Library](https://dl.acm.org/doi/10.1145/237170.237257). Covers
  temporally coherent painterly marks, relevant to the project's history pass.
- Kyprianidis, J. E., Kang, H., and Döllner, J. “Image and Video Abstraction by
  Anisotropic Kuwahara Filtering.” Computer Graphics Forum 28(7), 2009.
  [Project page](https://www.kyprianidis.com/p/pg2009/). Background for the
  orientation-aware underpainting used by Oil Painting mode.

### Cartoon and illustrative rendering

- Gooch, A., Gooch, B., Shirley, P., and Cohen, E. “A Non-Photorealistic
  Lighting Model for Automatic Technical Illustration.” SIGGRAPH 1998.
  [Paper page](https://users.cs.northwestern.edu/~ago820/SIG98/abstract.html).
  Establishes cool/warm lighting for shape communication. Lab 6 uses its own
  material ramps, so it is related background rather than an exact reproduction.
- Saito, T. and Takahashi, T. “Comprehensible Rendering of 3-D Shapes.”
  SIGGRAPH 1990. [ACM Digital Library](https://dl.acm.org/doi/10.1145/97879.97886).
  Classic image-space use of depth and other buffers for illustrative edges.
- Lake, A., Marshall, C., Harris, M., and Blackstein, M. “Stylized Rendering
  Techniques for Scalable Real-Time 3D Animation.” NPAR 2000.
  [ACM Digital Library](https://dl.acm.org/doi/10.1145/344779.344829). Practical
  real-time techniques for outlines and cartoon shading.
- Winnemöller, H., Olsen, S. C., and Gooch, B. “Real-Time Video Abstraction.”
  SIGGRAPH 2006. [ACM Digital Library](https://dl.acm.org/doi/10.1145/1141911.1142018).
  Relevant to edge-aware abstraction and temporally stable stylization.

## Reproducible captures

The executable accepts camera presets and PNG export for reports and inspection:

```powershell
xmake run lab6 --scene 1 --view 1 --capture overview.png
xmake run lab6 --scene 6 --view 2 --capture riverside.png
xmake run lab6 --gallery Gallery
```

PNG exports contain the viewport without the sidebar. Commands resolve output
paths relative to the caller. Single captures and galleries default to 1600×1000,
time 0 and single sampling. Use `--size 1440x900 --msaa 4 --time 2.5` to change
them. By default `--gallery` writes all 24 sceneN-viewM.png files. Adding
`--scene` or `--view` limits the set. Command-line exports replace existing
files of the same name.

The benchmark warms up for 12 frames, synchronizes the GPU before and after the
timed interval, and reports elapsed milliseconds per frame. It excludes scene
loading and PNG encoding. Run the regression suite with Python and Pillow.

```powershell
.\build\release\bin\lab6.exe --scene 5 --view 1 --original --benchmark 450
python -X utf8 tools/check_lab6.py .\build\release\bin\lab6.exe
```

## Submission

Include the scene assets, original CC0 license files, source and build config.
Exclude `build`, `.xmake`, `.git`, `.vs` and other generated build folders.
