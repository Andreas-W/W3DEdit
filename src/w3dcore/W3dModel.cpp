#include "W3dModel.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace w3d {

namespace {

// Read a fixed char[N] field as a std::string (stop at first NUL).
std::string fixedName(const char* p, size_t n) {
    size_t len = 0;
    while (len < n && p[len] != '\0') ++len;
    return std::string(p, len);
}

// Read a NUL-terminated string from a leaf chunk's raw bytes.
std::string leafString(const W3dChunk& c) {
    const char* p = reinterpret_cast<const char*>(c.data.data());
    size_t n = c.data.size();
    size_t len = 0;
    while (len < n && p[len] != '\0') ++len;
    return std::string(p, len);
}

// Interpret a leaf chunk's bytes as a packed array of T.
template <typename T>
std::vector<T> asArray(const W3dChunk& c) {
    std::vector<T> out;
    size_t count = c.data.size() / sizeof(T);
    out.resize(count);
    if (count)
        std::memcpy(out.data(), c.data.data(), count * sizeof(T));
    return out;
}

using Mat4 = std::array<float, 16>; // column-major

Mat4 identity() {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}

Mat4 multiply(const Mat4& a, const Mat4& b) { // a * b, column-major
    Mat4 r{};
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k)
                s += a[k * 4 + row] * b[col * 4 + k];
            r[col * 4 + row] = s;
        }
    return r;
}

// Local transform from a quaternion (x,y,z,w) + translation, column-major.
Mat4 makeLocal(const W3dQuaternionStruct& q, const W3dVectorStruct& t) {
    float x = q.Q[0], y = q.Q[1], z = q.Q[2], w = q.Q[3];
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;
    Mat4 m = identity();
    m[0] = 1 - 2 * (yy + zz); m[1] = 2 * (xy + wz);     m[2] = 2 * (xz - wy);
    m[4] = 2 * (xy - wz);     m[5] = 1 - 2 * (xx + zz); m[6] = 2 * (yz + wx);
    m[8] = 2 * (xz + wy);     m[9] = 2 * (yz - wx);     m[10] = 1 - 2 * (xx + yy);
    m[12] = t.X; m[13] = t.Y; m[14] = t.Z;
    return m;
}

// Transform a point by a column-major 4x4 (with translation).
void transformPoint(const Mat4& m, float x, float y, float z,
                    float& ox, float& oy, float& oz) {
    ox = m[0] * x + m[4] * y + m[8] * z + m[12];
    oy = m[1] * x + m[5] * y + m[9] * z + m[13];
    oz = m[2] * x + m[6] * y + m[10] * z + m[14];
}

// Inverse of a rigid (rotation+translation, no scale) transform.
Mat4 rigidInverse(const Mat4& m) {
    Mat4 r = identity();
    r[0] = m[0]; r[1] = m[4]; r[2] = m[8];   // transpose rotation
    r[4] = m[1]; r[5] = m[5]; r[6] = m[9];
    r[8] = m[2]; r[9] = m[6]; r[10] = m[10];
    float tx = m[12], ty = m[13], tz = m[14];
    r[12] = -(r[0] * tx + r[4] * ty + r[8] * tz);
    r[13] = -(r[1] * tx + r[5] * ty + r[9] * tz);
    r[14] = -(r[2] * tx + r[6] * ty + r[10] * tz);
    return r;
}

// --- 3D value noise -------------------------------------------------------
inline uint32 hashU(uint32 x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float hash3(int ix, int iy, int iz, uint32 seed) {
    uint32 h = hashU(uint32(ix) * 0x9e3779b1U ^ hashU(uint32(iy) * 0x85ebca77U ^
               hashU(uint32(iz) * 0xc2b2ae3dU ^ seed)));
    return float(h & 0xffffffU) / float(0x1000000U); // [0,1)
}
inline float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
// Value noise in [-1,1].
float valueNoise(float x, float y, float z, uint32 seed) {
    int ix = int(std::floor(x)), iy = int(std::floor(y)), iz = int(std::floor(z));
    float fx = x - ix, fy = y - iy, fz = z - iz;
    float u = fade(fx), v = fade(fy), w = fade(fz);
    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    float c000 = hash3(ix, iy, iz, seed),       c100 = hash3(ix+1, iy, iz, seed);
    float c010 = hash3(ix, iy+1, iz, seed),     c110 = hash3(ix+1, iy+1, iz, seed);
    float c001 = hash3(ix, iy, iz+1, seed),     c101 = hash3(ix+1, iy, iz+1, seed);
    float c011 = hash3(ix, iy+1, iz+1, seed),   c111 = hash3(ix+1, iy+1, iz+1, seed);
    float x00 = lerp(c000, c100, u), x10 = lerp(c010, c110, u);
    float x01 = lerp(c001, c101, u), x11 = lerp(c011, c111, u);
    float y0 = lerp(x00, x10, v), y1 = lerp(x01, x11, v);
    return lerp(y0, y1, w) * 2.0f - 1.0f;
}

} // namespace

bool W3dModel::load(const std::string& path, std::string* error) {
    chunks_.clear();
    if (!readW3DFile(path, chunks_, error))
        return false;
    path_ = path;
    rebuild();
    return true;
}

bool W3dModel::saveAs(const std::string& path, std::string* error) {
    return writeW3DFile(path, chunks_, error);
}

void W3dModel::rebuild() {
    hierarchy_ = {};
    meshes_.clear();
    boxes_.clear();
    subObjects_.clear();
    hlodHierName_.clear();
    hasHLod_ = false;
    parseHierarchy();
    parseMeshes();
    parseHLod();
    computeBindPose();

    // Internal model base name: prefer hierarchy name, else first container.
    modelName_ = hierarchy_.name;
    if (modelName_.empty())
        for (const auto& m : meshes_)
            if (!m.containerName.empty()) { modelName_ = m.containerName; break; }
}

void W3dModel::parseHierarchy() {
    for (const auto& top : chunks_) {
        if (top.id != W3D_CHUNK_HIERARCHY)
            continue;
        hierarchy_.present = true;
        if (const W3dChunk* h = top.findChild(W3D_CHUNK_HIERARCHY_HEADER)) {
            if (h->data.size() >= sizeof(W3dHierarchyStruct)) {
                const auto* hs =
                    reinterpret_cast<const W3dHierarchyStruct*>(h->data.data());
                hierarchy_.name = fixedName(hs->Name, W3D_NAME_LEN);
            }
        }
        if (const W3dChunk* pv = top.findChild(W3D_CHUNK_PIVOTS)) {
            auto raw = asArray<W3dPivotStruct>(*pv);
            for (const auto& ps : raw) {
                Pivot p;
                p.name = fixedName(ps.Name, W3D_NAME_LEN);
                p.parentIdx = ps.ParentIdx;
                p.translation = ps.Translation;
                p.rotation = ps.Rotation;
                hierarchy_.pivots.push_back(p);
            }
        }
        break;
    }
}

void W3dModel::parseMeshes() {
    for (const auto& top : chunks_) {
        if (top.id != W3D_CHUNK_MESH)
            continue;
        Mesh m;
        m.chunk = &top;

        if (const W3dChunk* h = top.findChild(W3D_CHUNK_MESH_HEADER3)) {
            if (h->data.size() >= sizeof(W3dMeshHeader3Struct)) {
                const auto* hs =
                    reinterpret_cast<const W3dMeshHeader3Struct*>(h->data.data());
                m.name = fixedName(hs->MeshName, W3D_NAME_LEN);
                m.containerName = fixedName(hs->ContainerName, W3D_NAME_LEN);
                m.numTris = hs->NumTris;
                m.numVerts = hs->NumVertices;
                m.attributes = hs->Attributes;
                m.sortLevel = hs->SortLevel;
            }
        }
        if (const W3dChunk* v = top.findChild(W3D_CHUNK_VERTICES))
            m.vertices = asArray<W3dVectorStruct>(*v);
        if (const W3dChunk* n = top.findChild(W3D_CHUNK_VERTEX_NORMALS))
            m.normals = asArray<W3dVectorStruct>(*n);
        if (const W3dChunk* t = top.findChild(W3D_CHUNK_TRIANGLES)) {
            auto tris = asArray<W3dTriStruct>(*t);
            m.triangles.reserve(tris.size());
            for (const auto& tr : tris)
                m.triangles.push_back({tr.Vindex[0], tr.Vindex[1], tr.Vindex[2]});
        }

        // Material names: VERTEX_MATERIALS -> VERTEX_MATERIAL -> NAME
        if (const W3dChunk* vms = top.findChild(W3D_CHUNK_VERTEX_MATERIALS)) {
            for (const auto& vm : vms->children) {
                if (vm.id != W3D_CHUNK_VERTEX_MATERIAL)
                    continue;
                if (const W3dChunk* nm =
                        vm.findChild(W3D_CHUNK_VERTEX_MATERIAL_NAME))
                    m.materialNames.push_back(leafString(*nm));
            }
        }

        // Texture names: TEXTURES -> TEXTURE -> TEXTURE_NAME (keep editable ptr)
        if (W3dChunk* texs =
                const_cast<W3dChunk&>(top).findChild(W3D_CHUNK_TEXTURES)) {
            for (auto& tex : texs->children) {
                if (tex.id != W3D_CHUNK_TEXTURE)
                    continue;
                if (W3dChunk* nm = tex.findChild(W3D_CHUNK_TEXTURE_NAME)) {
                    TextureRef ref;
                    ref.name = leafString(*nm);
                    ref.nameChunk = nm;
                    m.textures.push_back(ref);
                }
            }
        }

        // Material passes: record which materials/textures each pass uses, and
        // grab pass 0 / stage 0 texcoords for the viewport.
        auto distinct = [](const W3dChunk& c) {
            std::vector<uint32> v = asArray<uint32>(c), out;
            for (uint32 x : v) {
                bool dup = false;
                for (uint32 e : out) if (e == x) { dup = true; break; }
                if (!dup) out.push_back(x);
            }
            return out;
        };
        for (const auto& passChunk : top.children) {
            if (passChunk.id != W3D_CHUNK_MATERIAL_PASS)
                continue;
            int passIdx = int(m.passes.size());
            MeshPass mp;
            if (const W3dChunk* vmi =
                    passChunk.findChild(W3D_CHUNK_VERTEX_MATERIAL_IDS))
                mp.materialIds = distinct(*vmi);
            int stageIdx = 0;
            for (const auto& stage : passChunk.children) {
                if (stage.id != W3D_CHUNK_TEXTURE_STAGE)
                    continue;
                std::vector<uint32> texIds;
                if (const W3dChunk* tid = stage.findChild(W3D_CHUNK_TEXTURE_IDS))
                    texIds = distinct(*tid);
                mp.stageTextureIds.push_back(texIds);
                for (uint32 ti : texIds)
                    if (ti < m.textures.size())
                        m.textures[ti].usages.push_back({passIdx, stageIdx});
                if (passIdx == 0 && stageIdx == 0) {
                    if (const W3dChunk* uv =
                            stage.findChild(W3D_CHUNK_STAGE_TEXCOORDS))
                        m.texcoords = asArray<W3dTexCoordStruct>(*uv);
                }
                ++stageIdx;
            }
            m.passes.push_back(std::move(mp));
        }

        meshes_.push_back(std::move(m));
    }

    // Collision boxes (top-level BOX chunks, same level as meshes).
    for (const auto& top : chunks_) {
        if (top.id != W3D_CHUNK_BOX || top.data.size() < sizeof(W3dBoxStruct))
            continue;
        const auto* bs = reinterpret_cast<const W3dBoxStruct*>(top.data.data());
        CollisionBox b;
        b.name = fixedName(bs->Name, 2 * W3D_NAME_LEN);
        b.attributes = bs->Attributes;
        boxes_.push_back(std::move(b));
    }
}

void W3dModel::parseHLod() {
    for (const auto& top : chunks_) {
        if (top.id != W3D_CHUNK_HLOD)
            continue;
        hasHLod_ = true;
        if (const W3dChunk* h = top.findChild(W3D_CHUNK_HLOD_HEADER)) {
            // W3dHLodHeaderStruct: Version(4),LodCount(4),Name[16]@8,HierName[16]@24
            if (h->data.size() >= 40) {
                const char* p = reinterpret_cast<const char*>(h->data.data());
                hlodHierName_ = fixedName(p + 24, W3D_NAME_LEN);
            }
        }
        // Walk every LOD_ARRAY's sub-objects (use the first/highest LOD).
        const W3dChunk* arr = top.findChild(W3D_CHUNK_HLOD_LOD_ARRAY);
        if (!arr)
            continue;
        for (const auto& so : arr->children) {
            if (so.id != W3D_CHUNK_HLOD_SUB_OBJECT)
                continue;
            if (so.data.size() >= sizeof(W3dHLodSubObjectStruct)) {
                const auto* s =
                    reinterpret_cast<const W3dHLodSubObjectStruct*>(
                        so.data.data());
                HLodSubObject obj;
                obj.boneIndex = s->BoneIndex;
                obj.name = fixedName(s->Name, 2 * W3D_NAME_LEN);
                subObjects_.push_back(obj);
            }
        }
        break;
    }
}

void W3dModel::computeBindPose() {
    auto& pivots = hierarchy_.pivots;
    for (size_t i = 0; i < pivots.size(); ++i) {
        Mat4 local = makeLocal(pivots[i].rotation, pivots[i].translation);
        if (pivots[i].parentIdx == 0xffffffff ||
            pivots[i].parentIdx >= i) { // root or no valid parent
            pivots[i].worldMatrix = local;
        } else {
            pivots[i].worldMatrix =
                multiply(pivots[pivots[i].parentIdx].worldMatrix, local);
        }
    }
}

int W3dModel::meshBoneIndex(const Mesh& mesh) const {
    std::string full = mesh.containerName.empty()
                           ? mesh.name
                           : mesh.containerName + "." + mesh.name;
    for (const auto& so : subObjects_) {
        if (so.name == full || so.name == mesh.name) {
            if (so.boneIndex < hierarchy_.pivots.size())
                return int(so.boneIndex);
            break;
        }
    }
    return -1;
}

std::array<float, 16> W3dModel::meshWorldMatrix(const Mesh& mesh) const {
    int b = meshBoneIndex(mesh);
    if (b >= 0)
        return hierarchy_.pivots[b].worldMatrix;
    return identity();
}

std::vector<std::string> W3dModel::allTextureNames() const {
    std::vector<std::string> out;
    for (const auto& m : meshes_)
        for (const auto& t : m.textures) {
            bool dup = false;
            for (const auto& e : out)
                if (e == t.name) { dup = true; break; }
            if (!dup)
                out.push_back(t.name);
        }
    return out;
}

std::vector<MaterialEntry> W3dModel::materialList() const {
    std::vector<MaterialEntry> out;
    auto entryFor = [&](const std::string& name) -> MaterialEntry& {
        for (auto& e : out)
            if (e.name == name) return e;
        out.push_back({name, {}, {}});
        return out.back();
    };
    auto addUnique = [](std::vector<std::string>& v, const std::string& s) {
        if (s.empty()) return;
        for (const auto& e : v) if (e == s) return;
        v.push_back(s);
    };

    for (const auto& m : meshes_) {
        // Collect the textures used per pass so we can pair them with the
        // materials referenced in the same pass.
        for (size_t p = 0; p < m.passes.size(); ++p) {
            const auto& pass = m.passes[p];
            std::vector<std::string> passTextures;
            for (const auto& stageIds : pass.stageTextureIds)
                for (uint32 ti : stageIds)
                    if (ti < m.textures.size())
                        addUnique(passTextures, m.textures[ti].name);

            // Materials referenced by this pass (default to all if unspecified).
            std::vector<uint32> matIds = pass.materialIds;
            if (matIds.empty())
                for (uint32 i = 0; i < m.materialNames.size(); ++i)
                    matIds.push_back(i);
            for (uint32 mi : matIds) {
                if (mi >= m.materialNames.size()) continue;
                MaterialEntry& e = entryFor(m.materialNames[mi]);
                addUnique(e.objects, m.name);
                for (const auto& t : passTextures) addUnique(e.textures, t);
            }
        }
        // Meshes with materials but no passes: still list the material + object.
        if (m.passes.empty())
            for (const auto& mn : m.materialNames)
                addUnique(entryFor(mn).objects, m.name);
    }
    return out;
}

int W3dModel::renameTexture(const std::string& oldName,
                            const std::string& newName) {
    int changed = 0;
    // Walk the chunk tree directly so we catch every TEXTURE_NAME leaf.
    std::vector<W3dChunk*> stack;
    for (auto& c : chunks_)
        stack.push_back(&c);
    while (!stack.empty()) {
        W3dChunk* c = stack.back();
        stack.pop_back();
        if (c->id == W3D_CHUNK_TEXTURE_NAME && !c->hasSubchunks) {
            if (leafString(*c) == oldName) {
                c->data.assign(newName.begin(), newName.end());
                c->data.push_back('\0'); // keep NUL terminator
                ++changed;
            }
        }
        for (auto& ch : c->children)
            stack.push_back(&ch);
    }
    if (changed)
        rebuild(); // refresh typed views + pointers
    return changed;
}

namespace {

bool iequals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i]))
            return false;
    return true;
}

// Overwrite a fixed char[n] field at offset off with s (NUL-padded). Returns
// true if anything was written. Does not change the chunk's size.
bool writeFixed(std::vector<uint8>& data, size_t off, size_t n,
                const std::string& s) {
    if (off + n > data.size())
        return false;
    for (size_t i = 0; i < n; ++i)
        data[off + i] = (i < s.size()) ? uint8(s[i]) : 0;
    return true;
}

// Read a fixed char[n] field as string (stop at NUL).
std::string readFixed(const std::vector<uint8>& data, size_t off, size_t n) {
    if (off + n > data.size())
        return {};
    const char* p = reinterpret_cast<const char*>(data.data()) + off;
    size_t len = 0;
    while (len < n && p[len] != '\0') ++len;
    return std::string(p, len);
}

} // namespace

int W3dModel::renameModel(const std::string& newBaseIn, std::string* error) {
    const std::string oldBase = modelName_;
    if (oldBase.empty()) {
        if (error) *error = "model has no internal name to rename";
        return 0;
    }
    // char[16] fields hold up to 15 chars + NUL.
    std::string newBase = newBaseIn.substr(0, 15);
    if (iequals(newBase, oldBase))
        return 0;

    int changed = 0;
    bool overflow = false;

    // Rewrite a "Container.Part" name in a char[32] field at offset off: if the
    // part before the first '.' equals oldBase, swap in newBase, keeping the
    // ".Part" suffix. Used by HLOD sub-objects and BOX/SPHERE/RING primitives,
    // whose names must stay consistent with the renamed container.
    auto renamePrefix32 = [&](std::vector<uint8>& d, size_t off) {
        std::string full = readFixed(d, off, 32);
        auto dot = full.find('.');
        std::string prefix = (dot == std::string::npos) ? full : full.substr(0, dot);
        if (!iequals(prefix, oldBase))
            return;
        std::string rest = (dot == std::string::npos) ? std::string() : full.substr(dot);
        std::string replaced = newBase + rest;
        if (replaced.size() > 31) // char[32] -> 31 + NUL
            overflow = true;
        else if (writeFixed(d, off, 32, replaced))
            ++changed;
    };

    // Recursive walk; rewrite the specific name fields in each header chunk.
    std::vector<W3dChunk*> stack;
    for (auto& c : chunks_)
        stack.push_back(&c);
    while (!stack.empty()) {
        W3dChunk* c = stack.back();
        stack.pop_back();
        auto& d = c->data;
        switch (c->id) {
        case W3D_CHUNK_HIERARCHY_HEADER: // Version(4), Name[16]@4
            if (iequals(readFixed(d, 4, 16), oldBase) &&
                writeFixed(d, 4, 16, newBase)) ++changed;
            break;
        case W3D_CHUNK_HLOD_HEADER: // ...Name[16]@8, HierarchyName[16]@24
            if (iequals(readFixed(d, 8, 16), oldBase) &&
                writeFixed(d, 8, 16, newBase)) ++changed;
            if (iequals(readFixed(d, 24, 16), oldBase) &&
                writeFixed(d, 24, 16, newBase)) ++changed;
            break;
        case W3D_CHUNK_MESH_HEADER3: // ...ContainerName[16]@24
            if (iequals(readFixed(d, 24, 16), oldBase) &&
                writeFixed(d, 24, 16, newBase)) ++changed;
            break;
        case W3D_CHUNK_ANIMATION_HEADER: // Ver(4),Name[16]@4,HierName[16]@20
            if (iequals(readFixed(d, 4, 16), oldBase) &&
                writeFixed(d, 4, 16, newBase)) ++changed;
            if (iequals(readFixed(d, 20, 16), oldBase) &&
                writeFixed(d, 20, 16, newBase)) ++changed;
            break;
        case W3D_CHUNK_HLOD_SUB_OBJECT: // BoneIndex(4), Name[32]@4 "base.part"
            renamePrefix32(d, 4);
            break;
        case W3D_CHUNK_BOX:    // Version(4),Attributes(4),Name[32]@8 "base.part"
        case W3D_CHUNK_SPHERE: // same header layout as box
        case W3D_CHUNK_RING:
            renamePrefix32(d, 8);
            break;
        default:
            break;
        }
        for (auto& ch : c->children)
            stack.push_back(&ch);
    }

    if (overflow && error)
        *error = "new name too long for some sub-object name fields; "
                 "those were left unchanged";
    if (changed)
        rebuild();
    return changed;
}

namespace {

// Defined below: locates the PIVOTS (0x102) leaf inside the HIERARCHY chunk.
W3dChunk* findPivotsChunk(std::vector<W3dChunk>& chunks);

// Validate a name destined for a char[16] W3D name field. Returns false and
// fills *error when it cannot be stored verbatim.
bool validName(const std::string& s, const char* what, std::string* error) {
    if (s.empty()) {
        if (error) *error = std::string(what) + " name must not be empty";
        return false;
    }
    if (s.size() > 15) {
        if (error)
            *error = std::string(what) + " names are limited to 15 characters "
                     "(W3D char[16] field); \"" + s + "\" has " +
                     std::to_string(s.size());
        return false;
    }
    if (s.find('.') != std::string::npos) {
        if (error)
            *error = std::string(what) +
                     " names must not contain '.' (it separates the container "
                     "name from the object name)";
        return false;
    }
    for (unsigned char c : s)
        if (c < 0x20 || c == 0x7f) {
            if (error)
                *error = std::string(what) + " name contains a control character";
            return false;
        }
    return true;
}

// Split a "Container.Part" sub-object name. Without a '.' the whole string is
// the part and the container is empty.
void splitQualified(const std::string& full, std::string& container,
                    std::string& part) {
    auto dot = full.find('.');
    if (dot == std::string::npos) {
        container.clear();
        part = full;
    } else {
        container = full.substr(0, dot);
        part = full.substr(dot + 1);
    }
}

} // namespace

int W3dModel::renameMesh(size_t meshIndex, const std::string& newName,
                         std::string* error) {
    if (error) error->clear();
    if (meshIndex >= meshes_.size()) {
        if (error) *error = "mesh index out of range";
        return 0;
    }
    if (!validName(newName, "Mesh", error))
        return 0;

    const std::string oldName = meshes_[meshIndex].name;
    const std::string container = meshes_[meshIndex].containerName;
    if (iequals(oldName, newName))
        return 0;

    // Two meshes in the same container may not share a name: the HLOD
    // sub-object entries are matched by "Container.Mesh", so a duplicate would
    // make both entries point at the same object.
    for (size_t i = 0; i < meshes_.size(); ++i) {
        if (i == meshIndex) continue;
        if (iequals(meshes_[i].name, newName) &&
            iequals(meshes_[i].containerName, container)) {
            if (error)
                *error = "another mesh in this model is already named \"" +
                         meshes_[i].name + "\"";
            return 0;
        }
    }
    // "Container.NewName" must fit the char[32] sub-object name field.
    if (!container.empty() && container.size() + 1 + newName.size() > 31) {
        if (error)
            *error = "\"" + container + "." + newName +
                     "\" is too long for the 32-byte sub-object name field";
        return 0;
    }

    int changed = 0;
    std::vector<W3dChunk*> stack;
    for (auto& c : chunks_)
        stack.push_back(&c);
    while (!stack.empty()) {
        W3dChunk* c = stack.back();
        stack.pop_back();
        auto& d = c->data;
        switch (c->id) {
        case W3D_CHUNK_MESH_HEADER3:
            // Version(4), Attributes(4), MeshName[16]@8, ContainerName[16]@24.
            // Match on both so same-named meshes in other containers are left
            // alone.
            if (iequals(readFixed(d, 8, 16), oldName) &&
                iequals(readFixed(d, 24, 16), container) &&
                writeFixed(d, 8, 16, newName))
                ++changed;
            break;
        case W3D_CHUNK_HLOD_SUB_OBJECT: {
            // BoneIndex(4), Name[32]@4 — "Container.Mesh" (or a bare mesh
            // name). Same layout in the LOD, aggregate and proxy arrays.
            std::string cn, part;
            splitQualified(readFixed(d, 4, 32), cn, part);
            // Match the qualified form, and the unqualified one an exporter may
            // emit (meshBoneIndex() resolves both).
            if (!iequals(part, oldName) ||
                (!cn.empty() && !iequals(cn, container)))
                break;
            std::string replaced = cn.empty() ? newName : cn + "." + newName;
            if (writeFixed(d, 4, 32, replaced))
                ++changed;
            break;
        }
        default:
            break;
        }
        for (auto& ch : c->children)
            stack.push_back(&ch);
    }

    if (changed)
        rebuild(); // refresh typed views + chunk pointers
    return changed;
}

int W3dModel::renameBone(size_t pivotIndex, const std::string& newName,
                         std::string* error) {
    if (error) error->clear();
    if (!hierarchy_.present || pivotIndex >= hierarchy_.pivots.size()) {
        if (error)
            *error = hierarchy_.present ? "bone index out of range"
                                        : "this model has no in-file skeleton "
                                          "(its bones live in the *_SKL file)";
        return 0;
    }
    if (!validName(newName, "Bone", error))
        return 0;

    const std::string oldName = hierarchy_.pivots[pivotIndex].name;
    if (iequals(oldName, newName))
        return 0;
    // Bone names address pivots in the game's INI/script layer, so keep them
    // unique inside the skeleton.
    for (size_t i = 0; i < hierarchy_.pivots.size(); ++i)
        if (i != pivotIndex && iequals(hierarchy_.pivots[i].name, newName)) {
            if (error)
                *error = "another bone is already named \"" +
                         hierarchy_.pivots[i].name + "\"";
            return 0;
        }

    W3dChunk* pv = findPivotsChunk(chunks_);
    if (!pv) {
        if (error) *error = "PIVOTS chunk not found";
        return 0;
    }
    const size_t off = pivotIndex * sizeof(W3dPivotStruct); // Name[16] @ +0
    if (!writeFixed(pv->data, off, W3D_NAME_LEN, newName)) {
        if (error) *error = "PIVOTS chunk is truncated";
        return 0;
    }
    rebuild();
    return 1;
}

// ---- Geometry export settings ----------------------------------------------

namespace {

// Nth top-level chunk with the given id (meshes_ / boxes_ are collected in
// file order from the top level, so their indices line up with this).
W3dChunk* nthTopLevel(std::vector<W3dChunk>& chunks, uint32 id, size_t n) {
    for (auto& c : chunks)
        if (c.id == id && n-- == 0)
            return &c;
    return nullptr;
}

uint32 readU32(const std::vector<uint8>& d, size_t off) {
    uint32 v = 0;
    std::memcpy(&v, d.data() + off, sizeof v);
    return v;
}

void writeU32(std::vector<uint8>& d, size_t off, uint32 v) {
    std::memcpy(d.data() + off, &v, sizeof v);
}

bool isMovableGeoType(uint32 geo) {
    return geo == W3D_MESH_FLAG_GEOMETRY_TYPE_NORMAL ||
           geo == W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ALIGNED ||
           geo == W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ORIENTED;
}

} // namespace

bool W3dModel::meshGeometryTypeEditable(uint32 attributes) {
    return isMovableGeoType(attributes & W3D_MESH_FLAG_GEOMETRY_TYPE_MASK);
}

int W3dModel::setMeshAttributes(size_t meshIndex, uint32 attributes,
                                std::string* error) {
    if (error) error->clear();
    if (meshIndex >= meshes_.size()) {
        if (error) *error = "mesh index out of range";
        return 0;
    }
    W3dChunk* mesh = nthTopLevel(chunks_, W3D_CHUNK_MESH, meshIndex);
    W3dChunk* hdr = mesh ? mesh->findChild(W3D_CHUNK_MESH_HEADER3) : nullptr;
    if (!hdr || hdr->data.size() < sizeof(W3dMeshHeader3Struct)) {
        if (error) *error = "MESH_HEADER3 not found or truncated";
        return 0;
    }
    constexpr size_t kAttrOff = offsetof(W3dMeshHeader3Struct, Attributes);
    const uint32 cur = readU32(hdr->data, kAttrOff);

    const uint32 curGeo = cur & W3D_MESH_FLAG_GEOMETRY_TYPE_MASK;
    const uint32 newGeo = attributes & W3D_MESH_FLAG_GEOMETRY_TYPE_MASK;
    if (newGeo != curGeo &&
        !(isMovableGeoType(curGeo) && isMovableGeoType(newGeo))) {
        if (error)
            *error = "geometry type can only be switched between Normal, "
                     "Camera Aligned and Camera Oriented (skin and box "
                     "types describe the mesh data itself)";
        return 0;
    }
    constexpr uint32 kWritable =
        kEditableMeshFlags | W3D_MESH_FLAG_GEOMETRY_TYPE_MASK;
    if ((attributes & ~kWritable) != (cur & ~kWritable)) {
        if (error)
            *error = "only hide / two-sided / shadow / shatterable / "
                     "N-patchable / collision bits and the geometry type may "
                     "be changed";
        return 0;
    }
    if (attributes == cur)
        return 0;
    writeU32(hdr->data, kAttrOff, attributes);
    meshes_[meshIndex].attributes = attributes;
    return 1;
}

int W3dModel::setMeshSortLevel(size_t meshIndex, sint32 sortLevel,
                               std::string* error) {
    if (error) error->clear();
    if (meshIndex >= meshes_.size()) {
        if (error) *error = "mesh index out of range";
        return 0;
    }
    if (sortLevel < 0 || sortLevel > W3D_MAX_SORT_LEVEL) {
        if (error)
            *error = "sort level must be 0.." +
                     std::to_string(W3D_MAX_SORT_LEVEL);
        return 0;
    }
    W3dChunk* mesh = nthTopLevel(chunks_, W3D_CHUNK_MESH, meshIndex);
    W3dChunk* hdr = mesh ? mesh->findChild(W3D_CHUNK_MESH_HEADER3) : nullptr;
    if (!hdr || hdr->data.size() < sizeof(W3dMeshHeader3Struct)) {
        if (error) *error = "MESH_HEADER3 not found or truncated";
        return 0;
    }
    constexpr size_t kOff = offsetof(W3dMeshHeader3Struct, SortLevel);
    if (sint32(readU32(hdr->data, kOff)) == sortLevel)
        return 0;
    writeU32(hdr->data, kOff, uint32(sortLevel));
    meshes_[meshIndex].sortLevel = sortLevel;
    return 1;
}

int W3dModel::setBoxAttributes(size_t boxIndex, uint32 attributes,
                               std::string* error) {
    if (error) error->clear();
    if (boxIndex >= boxes_.size()) {
        if (error) *error = "box index out of range";
        return 0;
    }
    const uint32 kind =
        attributes & (W3D_BOX_ATTRIBUTE_ORIENTED | W3D_BOX_ATTRIBUTE_ALIGNED);
    if (kind != W3D_BOX_ATTRIBUTE_ORIENTED && kind != W3D_BOX_ATTRIBUTE_ALIGNED) {
        if (error) *error = "a box must be either oriented (OBBox) or aligned (AABox)";
        return 0;
    }
    W3dChunk* box = nthTopLevel(chunks_, W3D_CHUNK_BOX, boxIndex);
    if (!box || box->data.size() < sizeof(W3dBoxStruct)) {
        if (error) *error = "BOX chunk not found or truncated";
        return 0;
    }
    constexpr size_t kOff = offsetof(W3dBoxStruct, Attributes);
    const uint32 cur = readU32(box->data, kOff);
    if ((attributes & ~kEditableBoxFlags) != (cur & ~kEditableBoxFlags)) {
        if (error) *error = "only the box type and collision bits may be changed";
        return 0;
    }
    if (attributes == cur)
        return 0;
    writeU32(box->data, kOff, attributes);
    boxes_[boxIndex].attributes = attributes;
    return 1;
}

namespace {
// Locate the PIVOTS (0x102) leaf inside the HIERARCHY chunk.
W3dChunk* findPivotsChunk(std::vector<W3dChunk>& chunks) {
    for (auto& top : chunks)
        if (top.id == W3D_CHUNK_HIERARCHY)
            if (W3dChunk* p = top.findChild(W3D_CHUNK_PIVOTS))
                return p;
    return nullptr;
}
} // namespace

void W3dModel::clearFilters() {
    if (filterBackup_.empty())
        return;
    for (auto& b : filterBackup_)
        b.first->data = b.second; // restore pristine bytes
    filterBackup_.clear();
    filtersActive_ = false;
    rebuild();
}

void W3dModel::applyDeform(
    const std::function<std::function<void(float&, float&, float&)>(
        const float mn[3], const float size[3])>& build) {
    // Clean per-bone world matrices (bind pose) from the current state.
    std::vector<Mat4> cleanW;
    cleanW.reserve(hierarchy_.pivots.size());
    for (const auto& pivot : hierarchy_.pivots)
        cleanW.push_back(pivot.worldMatrix);

    // Model bounding box in world space (over all mesh vertices).
    float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
    for (const auto& mesh : meshes_) {
        int b = meshBoneIndex(mesh);
        Mat4 mw = (b >= 0 && b < int(cleanW.size())) ? cleanW[b] : identity();
        for (const auto& v : mesh.vertices) {
            float wx, wy, wz; transformPoint(mw, v.X, v.Y, v.Z, wx, wy, wz);
            float w[3] = {wx, wy, wz};
            for (int k = 0; k < 3; ++k) { mn[k] = std::min(mn[k], w[k]); mx[k] = std::max(mx[k], w[k]); }
        }
    }
    float size[3];
    for (int k = 0; k < 3; ++k) size[k] = (mx[k] > mn[k]) ? (mx[k] - mn[k]) : 1.0f;

    // Per-point world-space transform supplied by the caller.
    auto xform = build(mn, size);

    // --- displace pivots/bones (hierarchy-aware), build new world matrices ---
    std::vector<Mat4> newW(cleanW.size());
    std::vector<W3dVectorStruct> newTrans(cleanW.size());
    for (size_t i = 0; i < cleanW.size(); ++i) {
        float nox = cleanW[i][12], noy = cleanW[i][13], noz = cleanW[i][14];
        xform(nox, noy, noz); // desired new world origin
        const auto& piv = hierarchy_.pivots[i];
        Mat4 local;
        if (piv.parentIdx == 0xffffffffu || piv.parentIdx >= i) {
            newTrans[i] = {nox, noy, noz}; // root: world origin == local translation
        } else {
            const Mat4& pw = newW[piv.parentIdx];
            float ddx = nox - pw[12], ddy = noy - pw[13], ddz = noz - pw[14];
            // parent rotation inverse (transpose) * delta
            newTrans[i].X = pw[0] * ddx + pw[1] * ddy + pw[2] * ddz;
            newTrans[i].Y = pw[4] * ddx + pw[5] * ddy + pw[6] * ddz;
            newTrans[i].Z = pw[8] * ddx + pw[9] * ddy + pw[10] * ddz;
        }
        local = makeLocal(piv.rotation, newTrans[i]);
        if (piv.parentIdx == 0xffffffffu || piv.parentIdx >= i)
            newW[i] = local;
        else
            newW[i] = multiply(newW[piv.parentIdx], local);
    }

    // Write new pivot translations into the PIVOTS chunk.
    if (!newTrans.empty()) {
        if (W3dChunk* pv = findPivotsChunk(chunks_)) {
            size_t n = std::min<size_t>(newTrans.size(),
                                        pv->data.size() / sizeof(W3dPivotStruct));
            auto* arr = reinterpret_cast<W3dPivotStruct*>(pv->data.data());
            for (size_t i = 0; i < n; ++i)
                arr[i].Translation = newTrans[i];
        }
    }

    // --- displace geometry: land each vertex at xform(worldPos) ---
    size_t meshIdx = 0;
    for (auto& top : chunks_) {
        if (top.id != W3D_CHUNK_MESH)
            continue;
        if (meshIdx >= meshes_.size()) break;
        const Mesh& mesh = meshes_[meshIdx++];
        W3dChunk* vchunk = top.findChild(W3D_CHUNK_VERTICES);
        if (!vchunk) continue;
        int b = meshBoneIndex(mesh);
        Mat4 origMW = (b >= 0 && b < int(cleanW.size())) ? cleanW[b] : identity();
        Mat4 newMWInv = rigidInverse((b >= 0 && b < int(newW.size())) ? newW[b]
                                                                      : identity());
        size_t count = std::min(mesh.vertices.size(),
                                vchunk->data.size() / sizeof(W3dVectorStruct));
        auto* verts = reinterpret_cast<W3dVectorStruct*>(vchunk->data.data());
        for (size_t i = 0; i < count; ++i) {
            const auto& v = mesh.vertices[i];
            float wx, wy, wz; transformPoint(origMW, v.X, v.Y, v.Z, wx, wy, wz);
            xform(wx, wy, wz);
            float nx, ny, nz;
            transformPoint(newMWInv, wx, wy, wz, nx, ny, nz);
            verts[i] = {nx, ny, nz};
        }
    }

    rebuild();
}

void W3dModel::applyFilters(const NoiseParams& n, const SquishParams& s) {
    lastNoise_ = n;
    lastSquish_ = s;
    if (!n.enabled && !s.enabled) {
        clearFilters();
        return;
    }
    // Capture pristine bytes once (PIVOTS + every mesh's VERTICES leaf).
    if (filterBackup_.empty()) {
        if (W3dChunk* pv = findPivotsChunk(chunks_))
            filterBackup_.emplace_back(pv, pv->data);
        for (auto& top : chunks_)
            if (top.id == W3D_CHUNK_MESH)
                if (W3dChunk* v = top.findChild(W3D_CHUNK_VERTICES))
                    filterBackup_.emplace_back(v, v->data);
    }
    // Restore pristine, then recompute typed views so we work from clean data.
    for (auto& b : filterBackup_)
        b.first->data = b.second;
    rebuild();

    // --- Noise pass (procedural displacement), recomputed from pristine. ---
    if (n.enabled) {
        applyDeform([&](const float mn[3], const float size[3]) {
            float scale = (n.scale != 0.0f) ? n.scale : 1.0f;
            float lmn[3] = {mn[0], mn[1], mn[2]};
            float lsz[3] = {size[0], size[1], size[2]};
            return [=](float& x, float& y, float& z) {
                float c[3];
                if (n.normalized) {
                    c[0] = (x - lmn[0]) / lsz[0] * scale;
                    c[1] = (y - lmn[1]) / lsz[1] * scale;
                    c[2] = (z - lmn[2]) / lsz[2] * scale;
                } else {
                    c[0] = x / scale; c[1] = y / scale; c[2] = z / scale;
                }
                float ox = n.dispX * valueNoise(c[0], c[1], c[2], n.seed + 0x10);
                float oy = n.dispY * valueNoise(c[0], c[1], c[2], n.seed + 0x20);
                float oz = n.dispZ * valueNoise(c[0], c[1], c[2], n.seed + 0x30);
                // Taper along Z: scale the whole displacement by a height factor.
                if (n.taperZ) {
                    float tz = n.normalized ? (z - lmn[2]) / lsz[2] : z;
                    float factor;
                    if (std::abs(n.taperEndZ - n.taperStartZ) < 1e-6f) {
                        factor = (tz >= n.taperStartZ) ? 1.0f : n.taperAmount;
                    } else {
                        float a = (tz - n.taperStartZ) /
                                  (n.taperEndZ - n.taperStartZ);
                        a = std::min(1.0f, std::max(0.0f, a));
                        factor = n.taperAmount + a * (1.0f - n.taperAmount);
                    }
                    ox *= factor; oy *= factor; oz *= factor;
                }
                x += ox; y += oy; z += oz;
            };
        });
    }

    // --- Squish pass: global Z stretch + height-faded XY scale. -----------
    // Applied after noise, on the noised bounding box. XY is scaled about the
    // model's vertical (XY-center) axis; the scale fades from 1.0 at the Z=0
    // plane to xyAmount at the highest Z point. Z is scaled about Z=0.
    if (s.enabled) {
        applyDeform([&](const float mn[3], const float mx_size[3]) {
            float cx = mn[0] + mx_size[0] * 0.5f; // XY center of the bbox
            float cy = mn[1] + mx_size[1] * 0.5f;
            float topZ = mn[2] + mx_size[2];      // highest Z in the model
            return [=](float& x, float& y, float& z) {
                float h = (topZ > 1e-6f) ? z / topZ : 0.0f; // 0 at Z=0, 1 at top
                h = std::min(1.0f, std::max(0.0f, h));
                float t;
                switch (s.curve) {
                case SquishParams::Curve::Exp: t = h * h;            break;
                case SquishParams::Curve::Log: t = std::sqrt(h);     break;
                default:                       t = h;                break; // Linear
                }
                float fxy = 1.0f + (s.xyAmount - 1.0f) * t;
                x = cx + (x - cx) * fxy;
                y = cy + (y - cy) * fxy;
                z = z * s.zAmount;
            };
        });
    }

    filtersActive_ = true;
}

} // namespace w3d
