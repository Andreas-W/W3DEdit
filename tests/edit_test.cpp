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

    bool ok = hasNew && !hasOld && clean && fields > 0 && nameOk && subObjOk &&
              skelLinkOk && noStaleRefs && clean2;
    std::cout << (ok ? "EDIT TEST OK" : "EDIT TEST FAIL") << "\n";
    return ok ? 0 : 1;
}
