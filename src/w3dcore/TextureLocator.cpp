#include "TextureLocator.h"

#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

namespace w3d {

namespace {

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

// Candidate filenames to look for given a stored texture name. If the name
// already has a known image extension we try it verbatim first; otherwise we
// append each candidate extension.
std::vector<std::string> candidates(const std::string& name) {
    static const char* kExts[] = {".dds", ".tga", ".png", ".bmp", ".jpg"};
    std::vector<std::string> out;
    out.push_back(name); // as-is (covers names that already carry an extension)

    fs::path p(name);
    std::string stem = p.has_extension() ? p.stem().string() : name;
    for (const char* e : kExts) {
        out.push_back(stem + e);
        // also swap an existing extension for this one
        if (p.has_extension())
            out.push_back(stem + e);
    }
    return out;
}

// Case-insensitive lookup of `file` inside `dir`. Returns full path or "".
std::string findInDir(const fs::path& dir, const std::string& file) {
    std::error_code ec;
    if (!fs::is_directory(dir, ec))
        return {};
    // Fast path: exact name.
    fs::path direct = dir / file;
    if (fs::is_regular_file(direct, ec))
        return direct.string();
    // Slow path: case-insensitive scan.
    std::string want = toLower(file);
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file())
            continue;
        if (toLower(entry.path().filename().string()) == want)
            return entry.path().string();
    }
    return {};
}

} // namespace

std::string TextureLocator::resolve(const std::string& textureName) const {
    if (textureName.empty())
        return {};
    std::vector<fs::path> dirs;
    if (!modelDir_.empty())
        dirs.emplace_back(modelDir_);
    for (const auto& f : folders_)
        dirs.emplace_back(f);

    for (const auto& dir : dirs)
        for (const auto& cand : candidates(textureName)) {
            std::string hit = findInDir(dir, cand);
            if (!hit.empty())
                return hit;
        }
    return {};
}

} // namespace w3d
