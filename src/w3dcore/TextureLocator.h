// TextureLocator.h — resolve a W3D texture name to an actual file on disk.
// Search order: the model's own directory first, then each configured folder.
// Tries the stored name as-is, and with common extensions (.dds/.tga/.png/...),
// case-insensitively.
#pragma once

#include <string>
#include <vector>

namespace w3d {

class TextureLocator {
public:
    // Directory of the currently loaded model (searched first).
    void setModelDir(const std::string& dir) { modelDir_ = dir; }
    // Additional user-configured search folders, in priority order.
    void setSearchFolders(const std::vector<std::string>& folders) {
        folders_ = folders;
    }

    // Returns the full path to a matching file, or "" if none found.
    std::string resolve(const std::string& textureName) const;

    // Resolve an exact filename (no extension guessing), case-insensitive,
    // across the model dir + configured folders. "" if not found.
    std::string resolveExact(const std::string& fileName) const;

private:
    std::string modelDir_;
    std::vector<std::string> folders_;
};

} // namespace w3d
