// W3dStructs.h — Westwood W3D chunk IDs and on-disk structs.
// Derived from EA CnC_Generals_Zero_Hour WW3D2/w3d_file.h.
// All structs are little-endian, tightly packed (#pragma pack(1)).
#pragma once

#include <cstdint>

namespace w3d {

using uint8  = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using sint32 = std::int32_t;
using float32 = float;

// ---- Chunk IDs --------------------------------------------------------------
enum ChunkId : uint32 {
    W3D_CHUNK_MESH                          = 0x00000000,
    W3D_CHUNK_VERTICES                      = 0x00000002,
    W3D_CHUNK_VERTEX_NORMALS                = 0x00000003,
    W3D_CHUNK_MESH_USER_TEXT                = 0x0000000C,
    W3D_CHUNK_VERTEX_INFLUENCES             = 0x0000000E,
    W3D_CHUNK_MESH_HEADER3                  = 0x0000001F,
    W3D_CHUNK_TRIANGLES                     = 0x00000020,
    W3D_CHUNK_VERTEX_SHADE_INDICES          = 0x00000022,
    W3D_CHUNK_PRELIT_UNLIT                  = 0x00000023,
    W3D_CHUNK_PRELIT_VERTEX                 = 0x00000024,
    W3D_CHUNK_PRELIT_LIGHTMAP_MULTI_PASS    = 0x00000025,
    W3D_CHUNK_PRELIT_LIGHTMAP_MULTI_TEXTURE = 0x00000026,
    W3D_CHUNK_MATERIAL_INFO                 = 0x00000028,
    W3D_CHUNK_SHADERS                       = 0x00000029,
    W3D_CHUNK_VERTEX_MATERIALS              = 0x0000002A,
    W3D_CHUNK_VERTEX_MATERIAL               = 0x0000002B,
    W3D_CHUNK_VERTEX_MATERIAL_NAME          = 0x0000002C,
    W3D_CHUNK_VERTEX_MATERIAL_INFO          = 0x0000002D,
    W3D_CHUNK_VERTEX_MAPPER_ARGS0           = 0x0000002E,
    W3D_CHUNK_VERTEX_MAPPER_ARGS1           = 0x0000002F,
    W3D_CHUNK_TEXTURES                      = 0x00000030,
    W3D_CHUNK_TEXTURE                       = 0x00000031,
    W3D_CHUNK_TEXTURE_NAME                  = 0x00000032,
    W3D_CHUNK_TEXTURE_INFO                  = 0x00000033,
    W3D_CHUNK_MATERIAL_PASS                 = 0x00000038,
    W3D_CHUNK_VERTEX_MATERIAL_IDS           = 0x00000039,
    W3D_CHUNK_SHADER_IDS                    = 0x0000003A,
    W3D_CHUNK_DCG                           = 0x0000003B,
    W3D_CHUNK_DIG                           = 0x0000003C,
    W3D_CHUNK_SCG                           = 0x0000003E,
    W3D_CHUNK_TEXTURE_STAGE                 = 0x00000048,
    W3D_CHUNK_TEXTURE_IDS                   = 0x00000049,
    W3D_CHUNK_STAGE_TEXCOORDS               = 0x0000004A,
    W3D_CHUNK_PER_FACE_TEXCOORD_IDS         = 0x0000004B,
    W3D_CHUNK_HIERARCHY                     = 0x00000100,
    W3D_CHUNK_HIERARCHY_HEADER              = 0x00000101,
    W3D_CHUNK_PIVOTS                        = 0x00000102,
    W3D_CHUNK_PIVOT_FIXUPS                  = 0x00000103,
    W3D_CHUNK_ANIMATION                     = 0x00000200,
    W3D_CHUNK_ANIMATION_HEADER              = 0x00000201,
    W3D_CHUNK_ANIMATION_CHANNEL             = 0x00000202,
    W3D_CHUNK_BIT_CHANNEL                   = 0x00000203,
    W3D_CHUNK_COMPRESSED_ANIMATION          = 0x00000280,
    W3D_CHUNK_HMODEL                        = 0x00000300,
    W3D_CHUNK_LODMODEL                      = 0x00000400,
    W3D_CHUNK_COLLECTION                    = 0x00000420,
    W3D_CHUNK_POINTS                        = 0x00000440,
    W3D_CHUNK_LIGHT                         = 0x00000460,
    W3D_CHUNK_EMITTER                       = 0x00000500,
    W3D_CHUNK_AGGREGATE                     = 0x00000600,
    W3D_CHUNK_HLOD                          = 0x00000700,
    W3D_CHUNK_HLOD_HEADER                   = 0x00000701,
    W3D_CHUNK_HLOD_LOD_ARRAY                = 0x00000702,
    W3D_CHUNK_HLOD_SUB_OBJECT_ARRAY_HEADER  = 0x00000703,
    W3D_CHUNK_HLOD_SUB_OBJECT               = 0x00000704,
    W3D_CHUNK_HLOD_AGGREGATE_ARRAY          = 0x00000705,
    W3D_CHUNK_HLOD_PROXY_ARRAY              = 0x00000706,
    W3D_CHUNK_BOX                           = 0x00000740,
    W3D_CHUNK_SPHERE                        = 0x00000741,
    W3D_CHUNK_RING                          = 0x00000742,
    W3D_CHUNK_NULL_OBJECT                   = 0x00000750,
    W3D_CHUNK_DAZZLE                        = 0x00000900,
};

constexpr uint32 W3D_NAME_LEN = 16;

// ---- MESH_HEADER3.Attributes bits (w3d_file.h) -------------------------------
// Written by the 3ds Max exporter from the node's "W3D Export Settings".
constexpr uint32 W3D_MESH_FLAG_COLLISION_TYPE_MASK       = 0x00000FF0;
constexpr uint32 W3D_MESH_FLAG_COLLISION_TYPE_PHYSICAL   = 0x00000010;
constexpr uint32 W3D_MESH_FLAG_COLLISION_TYPE_PROJECTILE = 0x00000020;
constexpr uint32 W3D_MESH_FLAG_COLLISION_TYPE_VIS        = 0x00000040;
constexpr uint32 W3D_MESH_FLAG_COLLISION_TYPE_CAMERA     = 0x00000080;
constexpr uint32 W3D_MESH_FLAG_COLLISION_TYPE_VEHICLE    = 0x00000100;
constexpr uint32 W3D_MESH_FLAG_HIDDEN                    = 0x00001000;
constexpr uint32 W3D_MESH_FLAG_TWO_SIDED                 = 0x00002000;
constexpr uint32 W3D_MESH_FLAG_CAST_SHADOW               = 0x00008000;
constexpr uint32 W3D_MESH_FLAG_GEOMETRY_TYPE_MASK        = 0x00FF0000;
constexpr uint32 W3D_MESH_FLAG_GEOMETRY_TYPE_NORMAL      = 0x00000000;
constexpr uint32 W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ALIGNED  = 0x00010000;
constexpr uint32 W3D_MESH_FLAG_GEOMETRY_TYPE_SKIN        = 0x00020000;
constexpr uint32 W3D_MESH_FLAG_GEOMETRY_TYPE_OBSOLETE_SHADOW = 0x00030000;
constexpr uint32 W3D_MESH_FLAG_GEOMETRY_TYPE_AABOX       = 0x00040000;
constexpr uint32 W3D_MESH_FLAG_GEOMETRY_TYPE_OBBOX       = 0x00050000;
constexpr uint32 W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ORIENTED = 0x00060000;
constexpr uint32 W3D_MESH_FLAG_PRELIT_MASK               = 0x0F000000;
constexpr uint32 W3D_MESH_FLAG_PRELIT_UNLIT              = 0x01000000;
constexpr uint32 W3D_MESH_FLAG_PRELIT_VERTEX             = 0x02000000;
constexpr uint32 W3D_MESH_FLAG_PRELIT_LIGHTMAP_MULTI_PASS    = 0x04000000;
constexpr uint32 W3D_MESH_FLAG_PRELIT_LIGHTMAP_MULTI_TEXTURE = 0x08000000;
constexpr uint32 W3D_MESH_FLAG_SHATTERABLE               = 0x10000000;
constexpr uint32 W3D_MESH_FLAG_NPATCHABLE                = 0x20000000;

constexpr sint32 W3D_MAX_SORT_LEVEL = 32; // MAX_SORT_LEVEL

// ---- BOX (0x740) Attributes bits ---------------------------------------------
constexpr uint32 W3D_BOX_ATTRIBUTE_ORIENTED              = 0x00000001;
constexpr uint32 W3D_BOX_ATTRIBUTE_ALIGNED               = 0x00000002;
constexpr uint32 W3D_BOX_ATTRIBUTE_COLLISION_TYPE_MASK   = 0x00000FF0;
// The box collision bits share the mesh collision bit values.

#pragma pack(push, 1)

struct W3dVectorStruct {
    float32 X, Y, Z;
};

struct W3dQuaternionStruct {
    float32 Q[4]; // x, y, z, w
};

struct W3dTexCoordStruct {
    float32 U, V;
};

struct W3dRGBStruct {
    uint8 R, G, B, pad;
};

// --- Hierarchy ---
struct W3dHierarchyStruct {
    uint32          Version;
    char            Name[W3D_NAME_LEN];
    uint32          NumPivots;
    W3dVectorStruct Center;
};

struct W3dPivotStruct {
    char                Name[W3D_NAME_LEN];
    uint32              ParentIdx;       // 0xffffffff for root
    W3dVectorStruct     Translation;
    W3dVectorStruct     EulerAngles;
    W3dQuaternionStruct Rotation;
};

// --- Mesh ---
struct W3dMeshHeader3Struct {
    uint32          Version;
    uint32          Attributes;
    char            MeshName[W3D_NAME_LEN];
    char            ContainerName[W3D_NAME_LEN];
    uint32          NumTris;
    uint32          NumVertices;
    uint32          NumMaterials;
    uint32          NumDamageStages;
    sint32          SortLevel;
    uint32          PrelitVersion;
    uint32          FutureCounts[1];
    uint32          VertexChannels;
    uint32          FaceChannels;
    W3dVectorStruct Min;
    W3dVectorStruct Max;
    W3dVectorStruct SphCenter;
    float32         SphRadius;
};

struct W3dTriStruct {
    uint32          Vindex[3];
    uint32          Attributes;
    W3dVectorStruct Normal;
    float32         Dist;
};

struct W3dMaterialInfoStruct {
    uint32 PassCount;
    uint32 VertexMaterialCount;
    uint32 ShaderCount;
    uint32 TextureCount;
};

struct W3dTextureInfoStruct {
    uint16  Attributes;
    uint16  AnimType;
    uint32  FrameCount;
    float32 FrameRate;
};

// --- HLOD ---
struct W3dHLodHeaderStruct {
    uint32 Version;
    uint32 LodCount;
    char   Name[W3D_NAME_LEN];
    char   HierarchyName[W3D_NAME_LEN];
};

struct W3dHLodArrayHeaderStruct {
    uint32  ModelCount;
    float32 MaxScreenSize;
};

struct W3dHLodSubObjectStruct {
    uint32 BoneIndex;
    char   Name[2 * W3D_NAME_LEN]; // "containername.meshname"
};

// --- Collision box (0x740) ---
struct W3dBoxStruct {
    uint32          Version;
    uint32          Attributes;
    char            Name[2 * W3D_NAME_LEN]; // "containername.boxname"
    W3dRGBStruct    Color;
    W3dVectorStruct Center;
    W3dVectorStruct Extent;
};

#pragma pack(pop)

} // namespace w3d
