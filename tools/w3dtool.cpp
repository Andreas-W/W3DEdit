// w3dtool — CLI: load a W3D and save it (optionally renaming the model), so we
// can inspect exactly what the writer produces.
//   w3dtool in.w3d out.w3d            # no-edit save (should be byte-identical)
//   w3dtool in.w3d out.w3d NEWNAME    # rename internal model name, then save
//   w3dtool in.w3d out.w3d - OLD NEW  # rename a texture (NEWNAME='-' skips)
#include "W3dModel.h"
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "usage: w3dtool in.w3d out.w3d [NEWNAME] [OLDTEX NEWTEX]\n";
        return 2;
    }
    w3d::W3dModel m;
    std::string err;
    if (!m.load(argv[1], &err)) { std::cerr << "load: " << err << "\n"; return 1; }
    std::cout << "internal model name: " << m.modelName() << "\n";

    // w3dtool in.w3d --info  -> dump per-mesh texture/pass usage + material list
    if (argc >= 3 && std::string(argv[2]) == "--info") {
        std::cout << "\n-- meshes (texture -> pass/stage usage) --\n";
        for (const auto& mesh : m.meshes()) {
            std::cout << "  " << mesh.name << " (" << mesh.passes.size()
                      << " pass)\n";
            for (const auto& t : mesh.textures) {
                std::cout << "    tex " << t.name << " used in:";
                for (const auto& u : t.usages)
                    std::cout << " P" << u.pass << "/S" << u.stage;
                if (t.usages.empty()) std::cout << " (none)";
                std::cout << "\n";
            }
        }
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
