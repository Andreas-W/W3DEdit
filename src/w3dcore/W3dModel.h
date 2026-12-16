// W3dModel.h — typed, read/edit view layered over the byte-preserving chunk
// tree. Owns the chunk tree; typed accessors point back into it so edits
// (texture renames) write straight into the bytes that get re-serialized.
#pragma once

#include "ChunkTree.h"
#include "W3dStructs.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace w3d {

struct Pivot {
    std::string         name;
    uint32              parentIdx = 0xffffffff;
    W3dVectorStruct     translation{};
    W3dQuaternionStruct rotation{};
    // World bind-pose transform as a 4x4 column-major matrix (OpenGL layout).
    std::array<float, 16> worldMatrix{};
};

struct Hierarchy {
    bool               present = false;
    std::string        name;
    std::vector<Pivot> pivots;
};

// Where a texture is referenced: which render pass and texture stage.
struct TexUsage {
    int pass = 0;
    int stage = 0;
};

// One texture name reference, with a pointer to the TEXTURE_NAME leaf so the
// UI can rename it in place.
struct TextureRef {
    std::string             name;
    W3dChunk*               nameChunk = nullptr; // TEXTURE_NAME (0x32) leaf
    std::vector<TexUsage>   usages;               // passes/stages using it
};

// One MATERIAL_PASS (0x38): which vertex materials and per-stage textures it
// uses (indices into the mesh's material / texture arrays; distinct values).
struct MeshPass {
    std::vector<uint32>              materialIds;     // VERTEX_MATERIAL_IDS 0x39
    std::vector<std::vector<uint32>> stageTextureIds; // [stage] TEXTURE_IDS 0x49
};

struct Mesh {
    std::string                  name;          // MeshName
    std::string                  containerName; // ContainerName
    uint32                       numTris = 0;
    uint32                       numVerts = 0;
    std::vector<W3dVectorStruct> vertices;
    std::vector<W3dVectorStruct> normals;
    std::vector<std::array<uint32, 3>> triangles;
    std::vector<W3dTexCoordStruct>     texcoords; // pass 0 / stage 0, may be empty
    std::vector<std::string>     materialNames;   // VERTEX_MATERIAL_NAME (0x2C)
    std::vector<TextureRef>      textures;         // TEXTURE_NAME (0x32)
    std::vector<MeshPass>        passes;           // MATERIAL_PASS (0x38)
    uint32                       attributes = 0;   // MESH_HEADER3.Attributes
    sint32                       sortLevel = 0;    // MESH_HEADER3.SortLevel
    const W3dChunk*              chunk = nullptr;  // owning MESH chunk
};

// Collision box primitive (BOX 0x740) — what the Max exporter writes for a
// node whose geometry type is "AABox" or "OBBox".
struct CollisionBox {
    std::string name;       // "Container.Box"
    uint32      attributes = 0;
};

// Aggregated entry for the model-wide Material List view.
struct MaterialEntry {
    std::string              name;     // vertex material name
    std::vector<std::string> textures; // distinct textures paired with it
    std::vector<std::string> objects;  // distinct meshes that use it
};

struct HLodSubObject {
    uint32      boneIndex = 0;
    std::string name; // "container.mesh"
};

class W3dModel {
public:
    bool load(const std::string& path, std::string* error = nullptr);
    bool saveAs(const std::string& path, std::string* error = nullptr);

    const std::string& path() const { return path_; }
    const Hierarchy& hierarchy() const { return hierarchy_; }
    const std::vector<Mesh>& meshes() const { return meshes_; }
    const std::vector<HLodSubObject>& subObjects() const { return subObjects_; }

    // Name of the skeleton this model's HLOD binds to. For skin (SKN) models
    // this references an EXTERNAL skeleton file (e.g. "AIRNGR_SKL"); for
    // self-contained models it equals the embedded hierarchy name. Empty if no
    // HLOD. See hierarchy().present to tell whether the skeleton is in-file.
    const std::string& hlodHierarchyName() const { return hlodHierName_; }
    bool hasHLod() const { return hasHLod_; }

    // Distinct texture names across all meshes.
    std::vector<std::string> allTextureNames() const;

    // Model-wide list of vertex materials, each with the textures it is paired
    // with (via passes) and the meshes that use it.
    std::vector<MaterialEntry> materialList() const;

    // Rename every TEXTURE_NAME whose current value equals oldName.
    // Returns count changed. Re-derives typed views afterward.
    int renameTexture(const std::string& oldName, const std::string& newName);

    // The model's internal base name (HIERARCHY/HLOD name) — conventionally
    // equal to the filename stem.
    std::string modelName() const { return modelName_; }

    // Rewrite the embedded internal model name (HIERARCHY_HEADER, HLOD_HEADER
    // Name+HierarchyName, every MESH_HEADER3.ContainerName, HLOD_SUB_OBJECT
    // name prefixes, ANIMATION_HEADER Name+HierarchyName) from the current base
    // to newBase. Fixed-width fields, so no chunk sizes change. Part/mesh names
    // are preserved. newBase is truncated to fit (15 chars for char[16]); on
    // overflow of a sub-object name the field is left unchanged and *error is
    // set (but other fields still update). Returns number of fields rewritten.
    int renameModel(const std::string& newBase, std::string* error = nullptr);

    // Rename one mesh / sub-object (index into meshes()). Rewrites
    // MESH_HEADER3.MeshName and every name that refers to it: the
    // HLOD_SUB_OBJECT entries ("Container.Mesh", or bare "Mesh") in the LOD /
    // aggregate / proxy arrays. All other references (bone index, material and
    // texture ids) are numeric, so the mesh keeps its bone attachment and
    // materials. Name fields are char[16] => 15 chars max, and '.' is the
    // container separator so it is rejected. Returns the number of fields
    // rewritten; 0 with *error set if the new name was rejected.
    int renameMesh(size_t meshIndex, const std::string& newName,
                   std::string* error = nullptr);

    // Rename one bone / pivot (index into hierarchy().pivots). The PIVOTS
    // array is the only place a bone name is stored: HLOD sub-objects, vertex
    // influences (skins) and animation channels all address bones by index, so
    // attachments, skinning and animations are unaffected. char[16] => 15
    // chars max. Returns fields rewritten; 0 with *error set on rejection.
    int renameBone(size_t pivotIndex, const std::string& newName,
                   std::string* error = nullptr);

    // --- Geometry export settings ------------------------------------------
    // The 3ds Max "W3D Export Settings" panel options that survive export as
    // bits in MESH_HEADER3.Attributes (and, for collision boxes, in the BOX
    // chunk's Attributes). Settings that are only consumed by the exporter
    // (Export Transform/Geometry, Vertex Alpha, Z Normals, Null/Dazzle/
    // Aggregate types) have no field to edit — see README.
    //
    // Bits of MESH_HEADER3.Attributes setMeshAttributes() may change. The
    // geometry type (mask 0x00FF0000) is editable only among Normal / Camera
    // Aligned / Camera Oriented; skin and prelit bits describe the mesh's data
    // layout and are never touched.
    static constexpr uint32 kEditableMeshFlags =
        W3D_MESH_FLAG_COLLISION_TYPE_PHYSICAL |
        W3D_MESH_FLAG_COLLISION_TYPE_PROJECTILE |
        W3D_MESH_FLAG_COLLISION_TYPE_VIS |
        W3D_MESH_FLAG_COLLISION_TYPE_CAMERA |
        W3D_MESH_FLAG_COLLISION_TYPE_VEHICLE | W3D_MESH_FLAG_HIDDEN |
        W3D_MESH_FLAG_TWO_SIDED | W3D_MESH_FLAG_CAST_SHADOW |
        W3D_MESH_FLAG_SHATTERABLE | W3D_MESH_FLAG_NPATCHABLE;
    static constexpr uint32 kEditableBoxFlags =
        W3D_BOX_ATTRIBUTE_ORIENTED | W3D_BOX_ATTRIBUTE_ALIGNED |
        W3D_MESH_FLAG_COLLISION_TYPE_PHYSICAL |
        W3D_MESH_FLAG_COLLISION_TYPE_PROJECTILE |
        W3D_MESH_FLAG_COLLISION_TYPE_VIS |
        W3D_MESH_FLAG_COLLISION_TYPE_CAMERA |
        W3D_MESH_FLAG_COLLISION_TYPE_VEHICLE;

    // True if the mesh's geometry type may be switched between Normal /
    // Camera Aligned / Camera Oriented (false for skins and obsolete types).
    static bool meshGeometryTypeEditable(uint32 attributes);

    // Write a new MESH_HEADER3.Attributes. Only kEditableMeshFlags and an
    // allowed geometry-type change are applied; anything else is rejected with
    // *error. Returns 1 if the stored value changed, else 0. Fixed-size field:
    // no chunk sizes change and typed-view pointers stay valid.
    int setMeshAttributes(size_t meshIndex, uint32 attributes,
                          std::string* error = nullptr);
    // MESH_HEADER3.SortLevel (Max: material "Static Sort Level"), 0..32.
    int setMeshSortLevel(size_t meshIndex, sint32 sortLevel,
                         std::string* error = nullptr);

    const std::vector<CollisionBox>& boxes() const { return boxes_; }
    // Write a new BOX Attributes (box type + collision bits). Exactly one of
    // ORIENTED / ALIGNED must be set.
    int setBoxAttributes(size_t boxIndex, uint32 attributes,
                         std::string* error = nullptr);

    // Bind-pose model matrix for a mesh, resolved through HLOD->bone->pivot.
    std::array<float, 16> meshWorldMatrix(const Mesh& mesh) const;
    // Bone/pivot index a mesh is attached to, or -1 if none.
    int meshBoneIndex(const Mesh& mesh) const;

    // --- Noise filter (procedural displacement) ---------------------------
    struct NoiseParams {
        bool   enabled = false;
        float  scale = 1.0f;   // world: units per noise cell; normalized: cells across bbox
        uint32 seed = 0;
        float  dispX = 0, dispY = 0, dispZ = 0; // displacement amplitude per axis
        bool   normalized = false;              // sample in bbox-normalized space
        // Taper the noise along Z: factor lerps 1.0 -> amount between startZ and
        // endZ (clamped outside). In normalized mode startZ/endZ are 0..1 of the
        // bounding box; in world mode they are world units.
        bool   taperZ = false;
        float  taperStartZ = 0, taperEndZ = 0, taperAmount = 0;
    };

    // --- Squish filter (global Z stretch + height-faded XY scale) ----------
    struct SquishParams {
        bool  enabled = false;
        float xyAmount = 1.0f; // XY scale factor reached at the highest Z point
        float zAmount = 1.0f;  // uniform Z scale factor (about the Z=0 plane)
        // How the XY scale ramps from 1.0 at Z=0 to xyAmount at the top.
        enum class Curve { Linear, Exp, Log } curve = Curve::Linear;
    };

    // Apply mesh filters (idempotent: always recomputed from the pristine
    // original). Order: noise first, then squish on the noised result. Displaces
    // every vertex and every pivot/bone origin in world space. Reversible via
    // clearFilters() until/unless saved.
    void applyFilters(const NoiseParams& n, const SquishParams& s);
    void clearFilters(); // restore pristine geometry + pivots
    bool filtersActive() const { return filtersActive_; }
    const NoiseParams&  lastNoise() const { return lastNoise_; }
    const SquishParams& lastSquish() const { return lastSquish_; }

private:
    void rebuild();
    // Apply one world-space point deformation to all vertices and pivot/bone
    // origins (hierarchy-aware), recomputing from the model's current state.
    // build() is handed the current world bounding box (min + size) and returns
    // the per-point transform to apply.
    void applyDeform(
        const std::function<std::function<void(float&, float&, float&)>(
            const float mn[3], const float size[3])>& build);
    void parseHierarchy();
    void parseMeshes();
    void parseHLod();
    void computeBindPose();

    std::string             path_;
    std::string             modelName_;
    std::vector<W3dChunk>   chunks_;
    Hierarchy               hierarchy_;
    std::vector<Mesh>       meshes_;
    std::vector<CollisionBox> boxes_;
    std::vector<HLodSubObject> subObjects_;
    std::string             hlodHierName_;
    bool                    hasHLod_ = false;

    // Filter reversibility: pristine bytes of touched VERTICES/PIVOTS chunks.
    std::vector<std::pair<W3dChunk*, std::vector<uint8>>> filterBackup_;
    bool                    filtersActive_ = false;
    NoiseParams             lastNoise_;
    SquishParams            lastSquish_;
};

} // namespace w3d
