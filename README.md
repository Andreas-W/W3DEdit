# W3DEdit

C++ GUI editor for Westwood **.W3D** model files (Command & Conquer Generals /
Zero Hour). Reads and writes W3D with byte-faithful round-trip, shows the model
in a textured 3D view, lists subobjects with their materials/textures, lets you
rename textures, objects and bones, and saves under a new name.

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
- **Renaming objects and bones**: in the *Subobjects* tab, a mesh row or a bone
  row is renamed in place (double-click, **F2**, or right-click → *Rename*).
  Renaming a mesh also rewrites the `HLOD_SUB_OBJECT` entry that names it
  (`Container.Mesh`), so the object keeps its bone attachment, materials and
  textures — everything else references it numerically. Renaming a bone touches
  only the `PIVOTS` name: meshes, skin vertex influences and animation channels
  address bones by *index*, so nothing detaches or moves. Names are validated
  against the W3D format: max 15 characters (`char[16]`), no `.` (it separates
  container from object name), and no duplicates within the same container /
  skeleton — a rejected rename reverts with an explanation and never touches the
  file. Bones can only be renamed in the file that owns them (an in-file
  skeleton or a `*_SKL`); a `*_SKN` shows its skeleton as an external reference.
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
- **Tools → Geometry Settings** (also right-click a mesh → *Geometry
  settings…*): edit the 3ds Max *W3D Export Settings* that are stored in the
  file, one row per mesh / collision box. Select several rows to change them
  together; clicking a flag's column header toggles it on the selected rows (all
  rows if none selected). Changes are written into fixed-size header fields, so
  nothing else in the file moves. What is stored vs. export-only (checked
  against the `max2w3d` exporter source, `meshsave.cpp` / `colboxsave.cpp`):

  | Max setting | In the file? | Where |
  |---|---|---|
  | Hide, 2-Sided, Cast Shadow, Shatterable, NPatchable | yes, editable | `MESH_HEADER3.Attributes` bits |
  | Collision: Physical, Projectile, Vis, Camera, Vehicle | yes, editable | mesh `Attributes`, or `BOX` `Attributes` |
  | Geometry type Normal / Camera Aligned / Camera Oriented | yes, editable | mesh `Attributes` geometry-type field |
  | Geometry type AABox / OBBox | yes, editable | `BOX` (0x740) `Attributes` |
  | Static Sort Level (material) | yes, editable | `MESH_HEADER3.SortLevel` (0–32) |
  | Skin, Prelit | yes, read-only | follow from the mesh data (influences / prelit chunks) |
  | Export Transform / Export Geometry | no | decide whether a pivot / mesh exists |
  | Vertex Alpha | no | baked into the vertex-colour alpha |
  | Z Normals | no | baked into the vertex normals |
  | Null, Dazzle, Aggregate types | no | separate chunk kinds |

  Like the exporter, collision bits are not offered for skin / camera-aligned
  / camera-oriented meshes (switching a mesh to a camera type clears them).
  The engine ignores *Shatterable*. The subobject tree's detail column shows
  hidden / 2-sided / shadow / camera / collision tags.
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
- `edit_fidelity` — rename a texture (different length), the internal model
  name, a mesh and a bone; save, reload; the new names are present, the old ones
  are gone, every mesh keeps the same bone binding (`meshBoneIndex`), the HLOD
  sub-object entries carry the new mesh name, invalid names (too long, dotted,
  empty, duplicate) are refused without modifying the model, and the output is
  structurally valid. Runs against both a vehicle and a `*_SKN` skin.
- `bone_rename_skeleton` / `bone_rename_hierarchy` — `w3dtool <file>
  --renamebone`: rename a bone, save, reload; the name stuck, the pivot count,
  parent indices and translations are untouched, and bad names are refused.
  Covers `*_SKL` skeleton files, which carry no textures for `edit_test`.
- `geometry_settings[_skin|_teslacoil]` — `w3dtool <file> --geoflags`: flip
  shadow / two-sided / hidden and the sort level on every mesh (and type +
  collision on every box), save, reload; the values stuck, only header bytes
  changed, restoring them is byte-identical, and protected bits (prelit, skin
  type) / out-of-range sort levels are refused.

## Notes

- Multi-pass/multi-material meshes: the viewport renders pass 0 / stage 0; all
  passes' textures are still listed and editable in the panel.
- Animation (chunk 0x0200) and any unrecognized chunks are preserved verbatim.
- The sample `Data/` ships no texture images, so textures show **MISSING** until
  you point Options at a folder containing them.
