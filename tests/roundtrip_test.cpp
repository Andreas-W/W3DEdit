// roundtrip_test.cpp — proves the chunk tree round-trips byte-for-byte.
// Reads every .W3D under the Data dir, serializes it back, and compares bytes.
#include "ChunkTree.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;
using namespace w3d;

static std::vector<uint8> readAll(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

static bool roundtripOne(const fs::path& file) {
    std::vector<uint8> original = readAll(file.string());

    std::vector<W3dChunk> chunks;
    std::string err;
    if (!readW3DFile(file.string(), chunks, &err)) {
        std::cerr << "  PARSE FAIL: " << err << "\n";
        return false;
    }
    std::vector<uint8> rewritten;
    serializeChunks(chunks, rewritten);

    if (rewritten.size() != original.size()) {
        std::cerr << "  SIZE MISMATCH: orig=" << original.size()
                  << " rewritten=" << rewritten.size() << "\n";
        return false;
    }
    for (size_t i = 0; i < original.size(); ++i) {
        if (original[i] != rewritten[i]) {
            std::cerr << "  BYTE MISMATCH at offset " << i << "\n";
            return false;
        }
    }
    return true;
}

int main(int argc, char** argv) {
    fs::path dataDir = (argc > 1) ? argv[1] : "Data";
    if (!fs::exists(dataDir)) {
        std::cerr << "Data dir not found: " << dataDir << "\n";
        return 2;
    }
    int total = 0, passed = 0;
    for (const auto& entry : fs::recursive_directory_iterator(dataDir)) {
        if (!entry.is_regular_file())
            continue;
        std::string ext = entry.path().extension().string();
        for (auto& c : ext) c = static_cast<char>(::tolower(c));
        if (ext != ".w3d")
            continue;
        ++total;
        std::cout << "Round-trip: " << entry.path().filename().string() << " ... ";
        bool ok = roundtripOne(entry.path());
        std::cout << (ok ? "OK" : "FAIL") << "\n";
        if (ok) ++passed;
    }
    std::cout << passed << "/" << total << " files round-tripped byte-identical\n";
    return (passed == total && total > 0) ? 0 : 1;
}
