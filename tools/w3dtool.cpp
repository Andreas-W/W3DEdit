// w3dtool — CLI: load a W3D and save it (optionally renaming the model), so we
// can inspect exactly what the writer produces.
//   w3dtool in.w3d out.w3d            # no-edit save (should be byte-identical)
//   w3dtool in.w3d out.w3d NEWNAME    # rename internal model name, then save
//   w3dtool in.w3d out.w3d - OLD NEW  # rename a texture (NEWNAME='-' skips)
//   w3dtool in.w3d --renamebone       # self-test: bone rename round-trip
//   w3dtool in.w3d --geoflags         # self-test: geometry settings round-trip
#include "TextureLocator.h"
#include "W3dModel.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

// Mirror of EditMeshTexturesDialog's suffix algorithm, for FS verification:
//   w3dtool in.w3d --suffix <searchDir> "<csv>" <replaceCur 0|1>
static int suffixDryRun(w3d::W3dModel& m, const std::string& dir,
                        const std::string& csv, bool replaceCur) {
    w3d::TextureLocator loc;
    loc.setSearchFolders({dir});
    auto lower = [](std::string s){ for(auto&c:s)c=(char)::tolower((unsigned char)c); return s; };
    std::vector<std::string> sfx; std::string cur;
    for (char c : csv + ",") { if (c==',') { // split+trim
            size_t a=cur.find_first_not_of(" \t"), b=cur.find_last_not_of(" \t");
            if (a!=std::string::npos) sfx.push_back(cur.substr(a,b-a+1));
            cur.clear(); } else cur+=c; }
    auto listed=[&](const std::string& t){ for(auto&s:sfx) if(lower(s)==lower(t)) return true; return false; };
    int n=0;
    for (const auto& name : m.allTextureNames()) {
        std::string stem = name; auto dot=stem.find_last_of('.'); if(dot!=std::string::npos) stem=stem.substr(0,dot);
        std::vector<std::string> cands;
        if (sfx.empty()) { // empty list + replaceCur => strip current suffix
            if (replaceCur) { auto us=stem.find_last_of('_'); if(us!=std::string::npos && us>0) cands.push_back(stem.substr(0,us)); }
        } else for (const auto& s : sfx) {
            std::string root=stem;
            if (replaceCur) { auto us=stem.find_last_of('_'); if(us!=std::string::npos && us>0 && listed(stem.substr(us+1))) root=stem.substr(0,us); }
            cands.push_back(root+"_"+s);
        }
        for (const auto& cand : cands) {
            if (lower(cand)==lower(stem)) continue;
            std::string hit=loc.resolveExact(cand+".dds"); if(hit.empty()) hit=loc.resolveExact(cand+".tga");
            if(!hit.empty()){ std::cout<<"  "<<name<<" -> "<<hit.substr(hit.find_last_of("/\\")+1)<<"\n"; ++n; break; }
        }
    }
    std::cout<<n<<" replacement(s) found\n";
    return n;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "usage: w3dtool in.w3d out.w3d [NEWNAME] [OLDTEX NEWTEX]\n";
        return 2;
    }
    w3d::W3dModel m;
    std::string err;
    if (!m.load(argv[1], &err)) { std::cerr << "load: " << err << "\n"; return 1; }
    std::cout << "internal model name: " << m.modelName() << "\n";

    // w3dtool in.w3d --noise  -> apply noise, then clear, verify reversibility
    if (argc >= 3 && std::string(argv[2]) == "--noise") {
        // snapshot raw file bytes
        std::vector<w3d::W3dChunk> before;
        w3d::readW3DFile(argv[1], before, nullptr);
        std::vector<w3d::uint8> a0; w3d::serializeChunks(before, a0);

        w3d::W3dModel::NoiseParams np;
        np.enabled = true; np.scale = 8.0f; np.seed = 1234;
        np.dispX = np.dispY = np.dispZ = 2.0f; np.normalized = false;
        // optional taper: --noise <startZ> <endZ> <amount>
        if (argc >= 6) {
            np.taperZ = true;
            np.taperStartZ = std::stof(argv[3]);
            np.taperEndZ = std::stof(argv[4]);
            np.taperAmount = std::stof(argv[5]);
        }

        // Gather clean world vertex positions for displacement measurement.
        auto worldVerts = [&]() {
            std::vector<std::array<float,3>> out;
            for (const auto& mesh : m.meshes()) {
                auto mw = m.meshWorldMatrix(mesh);
                for (const auto& v : mesh.vertices)
                    out.push_back({mw[0]*v.X+mw[4]*v.Y+mw[8]*v.Z+mw[12],
                                   mw[1]*v.X+mw[5]*v.Y+mw[9]*v.Z+mw[13],
                                   mw[2]*v.X+mw[6]*v.Y+mw[10]*v.Z+mw[14]});
            }
            return out;
        };
        w3d::W3dModel::SquishParams sp; // disabled: noise-only test path
        auto cleanV = worldVerts();
        m.applyFilters(np, sp);
        auto noisedV = worldVerts();
        float maxd = 0;
        for (size_t i = 0; i < cleanV.size() && i < noisedV.size(); ++i) {
            float dx=noisedV[i][0]-cleanV[i][0], dy=noisedV[i][1]-cleanV[i][1], dz=noisedV[i][2]-cleanV[i][2];
            maxd = std::max(maxd, std::sqrt(dx*dx+dy*dy+dz*dz));
        }
        std::cout << "max vertex world displacement: " << maxd << "\n";
        m.clearFilters(); m.applyFilters(np, sp); // restore noised state for byte check below
        std::vector<w3d::W3dChunk> chk;
        // serialize current model by saving to temp-in-memory: reuse saveAs path
        m.saveAs("__noise_tmp.w3d", nullptr);
        std::vector<w3d::W3dChunk> noised; w3d::readW3DFile("__noise_tmp.w3d", noised, nullptr);
        std::vector<w3d::uint8> aN; w3d::serializeChunks(noised, aN);

        m.clearFilters();
        m.saveAs("__noise_tmp.w3d", nullptr);
        std::vector<w3d::W3dChunk> cleared; w3d::readW3DFile("__noise_tmp.w3d", cleared, nullptr);
        std::vector<w3d::uint8> aC; w3d::serializeChunks(cleared, aC);
        std::remove("__noise_tmp.w3d");

        std::cout << "noise changed bytes: " << (aN != a0)
                  << "  reverts exactly: " << (aC == a0) << "\n";
        return (aN != a0 && aC == a0) ? 0 : 1;
    }

    // w3dtool in.w3d --suffix <dir> <replaceCur 0|1> [csv]   (csv may be empty)
    if (argc >= 5 && std::string(argv[2]) == "--suffix") {
        std::string csv = (argc >= 6) ? argv[5] : "";
        suffixDryRun(m, argv[3], csv, std::string(argv[4]) != "0");
        return 0;
    }

    // w3dtool in.w3d --renamebone  -> self-test: rename a bone, save, reload and
    // verify the name stuck while every index-based reference survived. Works on
    // skeleton (*_SKL) files, which carry no textures for edit_test to chew on.
    if (argc >= 3 && std::string(argv[2]) == "--renamebone") {
        const auto& pivots = m.hierarchy().pivots;
        if (!m.hierarchy().present || pivots.empty()) {
            std::cerr << "no in-file skeleton\n";
            return 1;
        }
        size_t idx = pivots.size() > 1 ? 1 : 0;
        std::string oldName = pivots[idx].name;
        // Snapshot the skeleton's structure: renaming must touch names only.
        std::vector<w3d::uint32> parentsBefore;
        std::vector<std::array<float, 3>> transBefore;
        for (const auto& p : pivots) {
            parentsBefore.push_back(p.parentIdx);
            transBefore.push_back({p.translation.X, p.translation.Y, p.translation.Z});
        }

        std::string berr;
        int n = m.renameBone(idx, "TESTBONE", &berr);
        std::cout << "renameBone[" << idx << "] " << oldName << " -> TESTBONE: "
                  << n << (berr.empty() ? "" : " (" + berr + ")") << "\n";

        // Bad names must be refused without changing anything.
        std::string rej;
        bool rejects = m.renameBone(idx, "WAY_TOO_LONG_BONE_NAME", &rej) == 0 && !rej.empty();
        rejects = rejects && m.renameBone(idx, "", &rej) == 0;
        rejects = rejects && m.renameBone(idx, "HAS.DOT", &rej) == 0;
        if (pivots.size() > 1) // duplicate of another bone
            rejects = rejects &&
                      m.renameBone(idx == 0 ? 1 : 0, "TESTBONE", &rej) == 0;

        m.saveAs("__bone_tmp.w3d", nullptr);
        w3d::W3dModel r;
        if (!r.load("__bone_tmp.w3d", &err)) { std::cerr << "reload: " << err << "\n"; return 1; }
        std::remove("__bone_tmp.w3d");

        const auto& after = r.hierarchy().pivots;
        bool nameOk = after.size() > idx && after[idx].name == "TESTBONE";
        for (const auto& p : after)
            if (p.name == oldName) nameOk = false;
        bool structOk = after.size() == parentsBefore.size();
        for (size_t i = 0; i < after.size() && structOk; ++i)
            structOk = after[i].parentIdx == parentsBefore[i] &&
                       after[i].translation.X == transBefore[i][0] &&
                       after[i].translation.Y == transBefore[i][1] &&
                       after[i].translation.Z == transBefore[i][2];
        std::cout << "bones=" << after.size() << " nameOk=" << nameOk
                  << " skeletonStructureIntact=" << structOk
                  << " rejectsBadNames=" << rejects << "\n";
        return (nameOk && structOk && rejects) ? 0 : 1;
    }

    // w3dtool in.w3d --geoflags -> self-test: flip editable geometry settings
    // on every mesh/box, save, reload and verify (a) they stuck, (b) only the
    // Attributes/SortLevel bytes differ, (c) restoring them is byte-identical,
    // (d) protected bits / bad values are rejected.
    if (argc >= 3 && std::string(argv[2]) == "--geoflags") {
        std::vector<w3d::W3dChunk> orig;
        w3d::readW3DFile(argv[1], orig, nullptr);
        std::vector<w3d::uint8> origBytes;
        w3d::serializeChunks(orig, origBytes);

        const auto meshesBefore = m.meshes();
        const auto boxesBefore = m.boxes();
        const w3d::uint32 kToggle = w3d::W3D_MESH_FLAG_CAST_SHADOW |
                                    w3d::W3D_MESH_FLAG_TWO_SIDED |
                                    w3d::W3D_MESH_FLAG_HIDDEN;
        int changed = 0;
        std::string e;
        for (size_t i = 0; i < meshesBefore.size(); ++i) {
            changed += m.setMeshAttributes(i, meshesBefore[i].attributes ^ kToggle, &e);
            if (!e.empty()) { std::cerr << "mesh " << i << ": " << e << "\n"; return 1; }
            changed += m.setMeshSortLevel(i, meshesBefore[i].sortLevel == 7 ? 8 : 7, &e);
        }
        for (size_t i = 0; i < boxesBefore.size(); ++i)
            changed += m.setBoxAttributes(
                i, boxesBefore[i].attributes ^ (w3d::W3D_BOX_ATTRIBUTE_ORIENTED |
                                               w3d::W3D_BOX_ATTRIBUTE_ALIGNED |
                                               w3d::W3D_MESH_FLAG_COLLISION_TYPE_CAMERA), &e);

        // Rejections: protected bits, skin type change, out-of-range sort.
        bool rejects = true;
        if (!meshesBefore.empty()) {
            w3d::uint32 a = m.meshes()[0].attributes;
            rejects = rejects && m.setMeshAttributes(0, a ^ w3d::W3D_MESH_FLAG_PRELIT_VERTEX, &e) == 0 && !e.empty();
            rejects = rejects && m.setMeshSortLevel(0, 33, &e) == 0 && !e.empty();
            rejects = rejects && m.setMeshSortLevel(0, -1, &e) == 0;
            for (size_t i = 0; i < m.meshes().size(); ++i) {
                w3d::uint32 ai = m.meshes()[i].attributes;
                if (w3d::W3dModel::meshGeometryTypeEditable(ai)) continue;
                w3d::uint32 bad = (ai & ~w3d::W3D_MESH_FLAG_GEOMETRY_TYPE_MASK) |
                                  w3d::W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ALIGNED;
                rejects = rejects && m.setMeshAttributes(i, bad, &e) == 0 && !e.empty();
                break;
            }
        }
        if (!boxesBefore.empty())
            rejects = rejects && m.setBoxAttributes(0, m.boxes()[0].attributes |
                                    w3d::W3D_BOX_ATTRIBUTE_ORIENTED |
                                    w3d::W3D_BOX_ATTRIBUTE_ALIGNED, &e) == 0;

        m.saveAs("__geo_tmp.w3d", nullptr);
        w3d::W3dModel r;
        if (!r.load("__geo_tmp.w3d", &err)) { std::cerr << "reload: " << err << "\n"; return 1; }
        std::vector<w3d::uint8> editedBytes;
        { std::vector<w3d::W3dChunk> c; w3d::readW3DFile("__geo_tmp.w3d", c, nullptr);
          w3d::serializeChunks(c, editedBytes); }
        std::remove("__geo_tmp.w3d");

        bool stuck = r.meshes().size() == meshesBefore.size() &&
                     r.boxes().size() == boxesBefore.size();
        for (size_t i = 0; stuck && i < meshesBefore.size(); ++i)
            stuck = r.meshes()[i].attributes == (meshesBefore[i].attributes ^ kToggle) &&
                    r.meshes()[i].sortLevel == (meshesBefore[i].sortLevel == 7 ? 8 : 7) &&
                    r.meshes()[i].numVerts == meshesBefore[i].numVerts;
        for (size_t i = 0; stuck && i < boxesBefore.size(); ++i)
            stuck = r.boxes()[i].attributes != boxesBefore[i].attributes;

        // Only header bytes may differ: count differing bytes and require the
        // file size be unchanged.
        size_t diff = 0;
        bool sameSize = editedBytes.size() == origBytes.size();
        for (size_t i = 0; sameSize && i < origBytes.size(); ++i)
            diff += editedBytes[i] != origBytes[i];
        bool sizeOk = sameSize && diff <= 8 * (meshesBefore.size() + boxesBefore.size());

        // Restore every setting -> must reproduce the original bytes exactly.
        for (size_t i = 0; i < meshesBefore.size(); ++i) {
            r.setMeshAttributes(i, meshesBefore[i].attributes, &e);
            r.setMeshSortLevel(i, meshesBefore[i].sortLevel, &e);
        }
        for (size_t i = 0; i < boxesBefore.size(); ++i)
            r.setBoxAttributes(i, boxesBefore[i].attributes, &e);
        r.saveAs("__geo_tmp2.w3d", nullptr);
        std::vector<w3d::uint8> restoredBytes;
        { std::vector<w3d::W3dChunk> c; w3d::readW3DFile("__geo_tmp2.w3d", c, nullptr);
          w3d::serializeChunks(c, restoredBytes); }
        std::remove("__geo_tmp2.w3d");
        bool restored = restoredBytes == origBytes;

        std::cout << "meshes=" << meshesBefore.size() << " boxes=" << boxesBefore.size()
                  << " changed=" << changed << " stuck=" << stuck
                  << " onlyHeaderBytes=" << sizeOk << " (" << diff << " bytes)"
                  << " restoredExact=" << restored << " rejects=" << rejects << "\n";
        return (changed > 0 && stuck && sizeOk && restored && rejects) ? 0 : 1;
    }

    // w3dtool in.w3d --info  -> dump per-mesh texture/pass usage + material list
    if (argc >= 3 && std::string(argv[2]) == "--info") {
        std::cout << "\n-- meshes (texture -> pass/stage usage) --\n";
        for (const auto& mesh : m.meshes()) {
            std::cout << "  " << mesh.name << " (" << mesh.passes.size()
                      << " pass) attr=0x" << std::hex << mesh.attributes
                      << std::dec << " sort=" << mesh.sortLevel << "\n";
            for (const auto& t : mesh.textures) {
                std::cout << "    tex " << t.name << " used in:";
                for (const auto& u : t.usages)
                    std::cout << " P" << u.pass << "/S" << u.stage;
                if (t.usages.empty()) std::cout << " (none)";
                std::cout << "\n";
            }
        }
        for (const auto& b : m.boxes())
            std::cout << "  box " << b.name << " attr=0x" << std::hex
                      << b.attributes << std::dec << "\n";
        std::cout << "\n-- material list --\n";
        for (const auto& e : m.materialList()) {
            std::cout << "  " << e.name << "\n    textures:";
            for (const auto& t : e.textures) std::cout << " " << t;
            std::cout << "\n    objects :";
            for (const auto& o : e.objects) std::cout << " " << o;
            std::cout << "\n";
        }
        return 0;
    }
    if (argc >= 4 && std::string(argv[3]) != "-") {
        int n = m.renameModel(argv[3], &err);
        std::cout << "renameModel -> " << argv[3] << ": " << n << " fields";
        if (!err.empty()) std::cout << " (note: " << err << ")";
        std::cout << "\n";
    }
    if (argc >= 6) {
        int n = m.renameTexture(argv[4], argv[5]);
        std::cout << "renameTexture " << argv[4] << " -> " << argv[5] << ": "
                  << n << " chunk(s)\n";
    }
    if (!m.saveAs(argv[2], &err)) { std::cerr << "save: " << err << "\n"; return 1; }
    std::cout << "wrote " << argv[2] << "\n";
    return 0;
}
