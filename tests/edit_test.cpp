// edit_test.cpp — verifies texture-rename write-back + Save As produce a valid
// W3D: rename a texture, save, reload, confirm the new name is present, the old
// is gone, and the saved file round-trips byte-identical (structurally valid).
#include "ChunkTree.h"
#include "W3dModel.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace fs = std::filesystem;
using namespace w3d;

static bool roundtripsClean(const std::string& path) {
    std::vector<W3dChunk> chunks;
    std::string err;
    if (!readW3DFile(path, chunks, &err)) return false;
    std::vector<uint8> a, b;
    serializeChunks(chunks, a);
    // re-parse the serialized bytes and serialize again -> must match
    std::vector<W3dChunk> c2;
    if (!parseChunks(a.data(), a.data() + a.size(), c2, &err)) return false;
    serializeChunks(c2, b);
    return a == b;
}

int main(int argc, char** argv) {
    std::string in = (argc > 1) ? argv[1] : "Data/AVLeopard.W3D";
    W3dModel model;
    std::string err;
    if (!model.load(in, &err)) {
        std::cerr << "load failed: " << err << "\n";
        return 2;
    }
    auto names = model.allTextureNames();
    if (names.empty()) {
        std::cerr << "no textures to rename\n";
        return 2;
    }
    std::string oldName = names.front();
    std::string newName = "RENAMED_TEXTURE_LONGER.tga"; // different length

    int changed = model.renameTexture(oldName, newName);
    std::cout << "renamed " << changed << " chunk(s): " << oldName << " -> "
              << newName << "\n";
    if (changed == 0) return 1;

    fs::path tmp = fs::temp_directory_path() / "w3dedit_edit_test.w3d";
    if (!model.saveAs(tmp.string(), &err)) {
        std::cerr << "save failed: " << err << "\n";
        return 1;
    }

    // Reload the saved file and check the rename stuck + parses.
    W3dModel reloaded;
    if (!reloaded.load(tmp.string(), &err)) {
        std::cerr << "reload failed: " << err << "\n";
        return 1;
    }
    auto names2 = reloaded.allTextureNames();
    bool hasNew = false, hasOld = false;
    for (auto& n : names2) {
        if (n == newName) hasNew = true;
        if (n == oldName) hasOld = true;
    }
    bool clean = roundtripsClean(tmp.string());

    std::cout << "saved file: hasNew=" << hasNew << " hasOld=" << hasOld
              << " structurallyValid=" << clean << "\n";
    fs::remove(tmp);

    // --- model (internal name) rename round-trip ---
    W3dModel m2;
    if (!m2.load(in, &err)) { std::cerr << "reload for rename failed\n"; return 1; }
    std::string oldBase = m2.modelName();
    std::string skelBefore = m2.hlodHierarchyName(); // external skeleton link (SKN)
    std::string newBase = "RENAMEDMODEL";
    std::string rerr;
    int fields = m2.renameModel(newBase, &rerr);
    std::cout << "renameModel " << oldBase << " -> " << newBase << ": "
              << fields << " fields changed\n";
    fs::path tmp2 = fs::temp_directory_path() / "w3dedit_rename_test.w3d";
    if (!m2.saveAs(tmp2.string(), &err)) { std::cerr << "save2 failed\n"; return 1; }
    W3dModel m3;
    if (!m3.load(tmp2.string(), &err)) { std::cerr << "reload2 failed\n"; return 1; }
    bool nameOk = (m3.modelName() == newBase) && (m3.modelName() != oldBase);
    bool clean2 = roundtripsClean(tmp2.string());
    // No name field anywhere may still hold the old base name after a rename
    // (a stale reference detaches that sub-object — this is what broke skin BOX
    // names). The external skeleton link uses a different name, so 0 expected.
    bool noStaleRefs = true;
    if (!oldBase.empty()) {
        std::ifstream rf(tmp2.string(), std::ios::binary);
        std::string hay((std::istreambuf_iterator<char>(rf)),
                        std::istreambuf_iterator<char>());
        noStaleRefs = (hay.find(oldBase) == std::string::npos);
    }
    // sub-object prefixes must have been updated too
    bool subObjOk = true;
    for (const auto& so : m3.subObjects())
        if (so.name.rfind(oldBase + ".", 0) == 0) subObjOk = false;
    // Skeleton-link rule:
    //  - external skeleton (skelBefore != oldBase, e.g. SKN -> *_SKL): the HLOD
    //    HierarchyName must stay untouched or the skin detaches from its bones.
    //  - self-contained (skelBefore == oldBase): the in-file hierarchy is the
    //    model itself, so the link is renamed along with it.
    bool externalSkeleton = !skelBefore.empty() && skelBefore != oldBase;
    bool skelLinkOk = externalSkeleton
                          ? (m3.hlodHierarchyName() == skelBefore)
                          : (skelBefore.empty() ||
                             m3.hlodHierarchyName() == newBase);
    std::cout << "renamed file: modelName=" << m3.modelName()
              << " nameOk=" << nameOk << " subObjOk=" << subObjOk
              << " skeletonLink=" << (skelBefore.empty() ? "(none)" : skelBefore)
              << " skelLinkOk=" << skelLinkOk
              << " noStaleRefs=" << noStaleRefs
              << " structurallyValid=" << clean2 << "\n";
    fs::remove(tmp2);

    // --- object (mesh) + bone rename round-trip -------------------------
    // Both must survive save/reload AND keep every cross-reference intact:
    //  - a mesh is bound to its bone through the HLOD sub-object entry, whose
    //    name is "Container.Mesh" -> renaming the mesh must rewrite it too, or
    //    the mesh detaches and renders at the origin.
    //  - a bone is referenced only by index (HLOD sub-objects, skin vertex
    //    influences, animation channels), so a bone rename must not move any
    //    mesh.
    W3dModel m4;
    if (!m4.load(in, &err)) { std::cerr << "reload for obj rename failed\n"; return 1; }

    // Record every mesh's bone binding before we touch anything.
    std::vector<int> bonesBefore;
    for (const auto& mesh : m4.meshes())
        bonesBefore.push_back(m4.meshBoneIndex(mesh));

    bool meshRenameOk = true, meshRejectOk = true, boneRenameOk = true;
    std::string oldMesh, newMesh = "RENAMEDOBJ", meshContainer;
    if (!m4.meshes().empty()) {
        oldMesh = m4.meshes()[0].name;
        meshContainer = m4.meshes()[0].containerName;

        // Rejections must leave the model untouched.
        std::string rej;
        meshRejectOk =
            m4.renameMesh(0, "THIS_NAME_IS_WAY_TOO_LONG", &rej) == 0 && !rej.empty();
        meshRejectOk &= m4.renameMesh(0, "HAS.DOT", &rej) == 0 && !rej.empty();
        meshRejectOk &= m4.renameMesh(0, "", &rej) == 0 && !rej.empty();
        if (m4.meshes().size() > 1) // duplicate name in the same container
            meshRejectOk &= m4.renameMesh(0, m4.meshes()[1].name, &rej) == 0 &&
                            !rej.empty();
        meshRejectOk &= (m4.meshes()[0].name == oldMesh);

        std::string merr;
        int mf = m4.renameMesh(0, newMesh, &merr);
        std::cout << "renameMesh " << oldMesh << " -> " << newMesh << ": " << mf
                  << " fields changed\n";
        meshRenameOk = (mf > 0) && merr.empty();
    }

    // Rename a non-root bone, if this file carries its own skeleton.
    std::string oldBone, newBone = "RENAMEDBONE";
    size_t boneIdx = m4.hierarchy().pivots.size() > 1 ? 1 : 0;
    if (m4.hierarchy().present && !m4.hierarchy().pivots.empty()) {
        oldBone = m4.hierarchy().pivots[boneIdx].name;
        std::string berr;
        boneRenameOk = m4.renameBone(boneIdx, newBone, &berr) == 1 && berr.empty();
        // A duplicate bone name must be refused.
        if (m4.hierarchy().pivots.size() > 1) {
            std::string dup;
            size_t other = (boneIdx == 0) ? 1 : 0;
            boneRenameOk &= m4.renameBone(other, newBone, &dup) == 0 && !dup.empty();
        }
        std::cout << "renameBone " << oldBone << " -> " << newBone << ": ok="
                  << boneRenameOk << "\n";
    } else {
        // Skin model: bones live in the external *_SKL, so this must be refused
        // with an explanation rather than silently doing nothing.
        std::string berr;
        boneRenameOk = m4.renameBone(0, newBone, &berr) == 0 && !berr.empty();
        std::cout << "renameBone on skin (no in-file skeleton) refused: "
                  << berr << "\n";
    }

    // Save As also rewrites the internal model name; do it here so the test
    // covers the real export path (object rename + model rename together).
    std::string combErr;
    m4.renameModel("RENAMEDOBJM", &combErr);

    fs::path tmp3 = fs::temp_directory_path() / "w3dedit_objrename_test.w3d";
    if (!m4.saveAs(tmp3.string(), &err)) { std::cerr << "save3 failed\n"; return 1; }
    W3dModel m5;
    if (!m5.load(tmp3.string(), &err)) { std::cerr << "reload3 failed\n"; return 1; }

    // Mesh name present, old name gone, bone binding unchanged for every mesh.
    bool meshNameOk = true, bindingOk = (m5.meshes().size() == bonesBefore.size());
    if (!oldMesh.empty()) {
        meshNameOk = false;
        for (const auto& mesh : m5.meshes()) {
            if (mesh.name == newMesh) meshNameOk = true;
            if (mesh.name == oldMesh) meshNameOk = false;
        }
    }
    for (size_t i = 0; i < m5.meshes().size() && i < bonesBefore.size(); ++i)
        if (m5.meshBoneIndex(m5.meshes()[i]) != bonesBefore[i]) bindingOk = false;

    // The HLOD sub-object entry must carry the new mesh name (and no stale one).
    bool subObjMeshOk = true;
    if (!oldMesh.empty() && !m5.subObjects().empty()) {
        bool sawNew = false;
        for (const auto& so : m5.subObjects()) {
            std::string part = so.name;
            auto d = part.find('.');
            if (d != std::string::npos) part = part.substr(d + 1);
            if (part == newMesh) sawNew = true;
            if (part == oldMesh) subObjMeshOk = false;
        }
        subObjMeshOk = subObjMeshOk && sawNew;
    }

    bool boneNameOk = true;
    if (!oldBone.empty()) {
        boneNameOk = (m5.hierarchy().pivots.size() > boneIdx) &&
                     (m5.hierarchy().pivots[boneIdx].name == newBone);
        for (const auto& p : m5.hierarchy().pivots)
            if (p.name == oldBone) boneNameOk = false;
    }
    bool clean3 = roundtripsClean(tmp3.string());
    std::cout << "obj/bone rename: meshNameOk=" << meshNameOk
              << " subObjMeshOk=" << subObjMeshOk
              << " bindingOk=" << bindingOk
              << " boneNameOk=" << boneNameOk
              << " rejectsBadNames=" << meshRejectOk
              << " structurallyValid=" << clean3 << "\n";
    fs::remove(tmp3);

    bool ok = hasNew && !hasOld && clean && fields > 0 && nameOk && subObjOk &&
              skelLinkOk && noStaleRefs && clean2 &&
              meshRenameOk && meshRejectOk && boneRenameOk && meshNameOk &&
              subObjMeshOk && bindingOk && boneNameOk && clean3;
    std::cout << (ok ? "EDIT TEST OK" : "EDIT TEST FAIL") << "\n";
    return ok ? 0 : 1;
}
