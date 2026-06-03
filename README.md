# W3DEdit

C++ GUI editor for Westwood **.W3D** model files (Command & Conquer Generals /
Zero Hour). Reads and writes W3D with byte-faithful round-trip, shows the model
in a textured 3D view, lists subobjects with their materials/textures, lets you
rename textures, and saves under a new name.

## Features

- **Byte-faithful read/write.** The file is parsed into a generic chunk tree
  that preserves *every* chunk verbatim (including ones the app never
  interprets — animation, emitters, etc.). Load→save with no edits is
  byte-identical. Editing a name recomputes all container sizes automatically.
- **3D viewport** (OpenGL, Qt): all meshes placed at hierarchy bind pose via the
  HLOD bone→pivot mapping, textured + simple directional lighting, orbit (LMB) /
  pan (RMB) / zoom (wheel).
- **Left browser, two tabs**: *Subobjects* (each mesh with its material/texture
  names, plus the skeleton/bones) and *Materials* — a model-wide list of vertex
  materials, each showing the textures it is paired with and the objects that
  use it. Texture names in the *Materials* tab are **double-click editable**
  (renames that texture everywhere in the model), and double-clicking an object
  jumps to it in the *Subobjects* tab.
- **Material/texture panel**: editable texture names; shows the **pass/stage**
  each texture is used in, whether it resolved to a file on disk, and the path.
- **Quality of life**: remembers the last open/save folders; warns about unsaved
  changes on exit; the 3D view uses **Z-up** (W3D convention).
- **Texture search folders**: model's own folder first, then user-configured
  folders (Options dialog, persisted via QSettings). Case-insensitive, tries
  `.dds/.tga/.png/.bmp/.jpg`.
- **Texture decoding**: DDS (DXT1/3/5 + uncompressed RGB/RGBA) and TGA
  (uncompressed + RLE, 24/32-bit) decoded in-process; other formats via Qt.
- **Skinned infantry models** (`*_SKN.w3d` + external `*_SKL.w3d` skeleton):
  read, rename, retexture and write all work. The subobject tree shows the
  referenced skeleton (external for a SKN, in-file bones for a SKL). Renaming a
  skin rewrites its own name (HLOD/container/sub-object) but **preserves the
  HLOD `HierarchyName`** so the link to the external `_SKL` skeleton is not
  broken. (Posed display of a skin requires its skeleton — not rendered yet.)
- **Tools → Edit Mesh/Textures**: a dialog to batch-swap textures to suffixed
  variants. Enter suffixes (e.g. `d, d1, e`); for each used texture it looks for
  `name_<suffix>.dds` (else `.tga`, case-insensitive) in the texture search
  folders and lists the matches. *Replace current suffix* swaps an existing
  listed suffix instead of appending; with the suffix box **empty** it strips the
  current suffix (uses the bare base texture). **Presets** save/load all dialog settings
  to a `.json` in the app settings folder. *Apply* commits, *Cancel* discards.
  *Mesh Filters* → **Noise**: a configurable 3D value-noise field (Scale, Seed,
  per-axis Displacement X/Y/Z, world-space or bounding-box-normalized) displaces
  every vertex **and** every bone/pivot origin in global space. It previews live
  in the 3D view and is fully reversible (toggle off / Cancel restores the
  original geometry byte-exactly, until the model is saved). Vertex normals are
  not recomputed. *Taper Z* (Start Z / End Z / Amount) scales the noise by a
  factor that is **Amount below Start Z** and **1.0 above End Z**, lerping
  between them — in world units, or 0..1 of the bounding box when Normalize is on.
- **Save As** to a new `.W3D`. The embedded **internal model name** (which
  Generals uses to identify the model — `HIERARCHY_HEADER.Name`, `HLOD_HEADER`
  Name/HierarchyName, every `MESH_HEADER3.ContainerName`, `HLOD_SUB_OBJECT` name
  prefixes, and `ANIMATION_HEADER` names) is automatically rewritten to match
  the new filename stem (uppercased). Without this, a renamed file still
  identifies as the original model and fails to load in the game / other tools.
  Mesh part names (CHASSIS, TURRET, …) are preserved. **W3D names are limited to
  15 characters** (`char[16]` fields), and the internal name must equal the
  filename or the model loads blank — so Save As rejects filename stems longer
  than 15 characters and prompts for a shorter one.

## Layout

```
src/w3dcore/        GUI-free core (chunk tree, typed model, texture locator)
  ChunkTree.*       generic byte-preserving chunk reader/writer
  W3dStructs.h      chunk IDs + on-disk structs (from EA WW3D2/w3d_file.h)
  W3dModel.*        typed view: hierarchy, meshes, materials, textures, HLOD
  TextureLocator.*  resolve texture name -> file path
src/gui/            Qt6 app (MainWindow, ViewportWidget, SubobjectTree,
                    MaterialPanel, OptionsDialog, TextureDecoder)
tests/              roundtrip_test (byte-identical), edit_test (rename fidelity)
Data/               sample models
```

## Build (Windows, MSVC + Qt6)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
      -DCMAKE_PREFIX_PATH="C:/Qt/6.8.1/msvc2022_64"
cmake --build build --config Release
# deploy Qt runtime next to the exe:
C:/Qt/6.8.1/msvc2022_64/bin/windeployqt.exe --release build/Release/W3DEdit.exe
```

Run: `build/Release/W3DEdit.exe [model.w3d]`

Core builds without Qt: `-DW3DEDIT_BUILD_GUI=OFF`.

## Tests

```powershell
ctest --test-dir build -C Release --output-on-failure
```

- `roundtrip` — every `.W3D` in `Data/` re-serializes byte-identical.
- `edit_fidelity` — rename a texture (different length), save, reload; the new
  name is present, the old is gone, and the output is structurally valid.

## Notes

- Multi-pass/multi-material meshes: the viewport renders pass 0 / stage 0; all
  passes' textures are still listed and editable in the panel.
- Animation (chunk 0x0200) and any unrecognized chunks are preserved verbatim.
- The sample `Data/` ships no texture images, so textures show **MISSING** until
  you point Options at a folder containing them.
