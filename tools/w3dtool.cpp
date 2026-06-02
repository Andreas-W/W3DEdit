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
