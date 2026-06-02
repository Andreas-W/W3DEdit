#include "ChunkTree.h"

#include <cstring>
#include <fstream>

namespace w3d {

namespace {
constexpr uint32 kSubchunkFlag = 0x80000000u;

inline uint32 readU32LE(const uint8* p) {
    return uint32(p[0]) | (uint32(p[1]) << 8) | (uint32(p[2]) << 16) |
           (uint32(p[3]) << 24);
}
inline void writeU32LE(std::vector<uint8>& v, uint32 x) {
    v.push_back(uint8(x & 0xff));
    v.push_back(uint8((x >> 8) & 0xff));
    v.push_back(uint8((x >> 16) & 0xff));
    v.push_back(uint8((x >> 24) & 0xff));
}
} // namespace

uint32 W3dChunk::payloadSize() const {
    if (!hasSubchunks)
        return static_cast<uint32>(data.size());
    uint32 total = 0;
    for (const auto& c : children)
        total += 8 + c.payloadSize();
    return total;
}

const W3dChunk* W3dChunk::findChild(uint32 chunkId) const {
    for (const auto& c : children)
        if (c.id == chunkId)
            return &c;
    return nullptr;
}
W3dChunk* W3dChunk::findChild(uint32 chunkId) {
    for (auto& c : children)
        if (c.id == chunkId)
            return &c;
    return nullptr;
}

bool parseChunks(const uint8* begin, const uint8* end,
                 std::vector<W3dChunk>& out, std::string* error) {
    const uint8* p = begin;
    while (p < end) {
        if (end - p < 8) {
            if (error) *error = "truncated chunk header";
            return false;
        }
        W3dChunk chunk;
        chunk.id = readU32LE(p);
        uint32 rawSize = readU32LE(p + 4);
        chunk.hasSubchunks = (rawSize & kSubchunkFlag) != 0;
        uint32 size = rawSize & ~kSubchunkFlag;
        p += 8;
        if (size > static_cast<uint32>(end - p)) {
            if (error) *error = "chunk size exceeds remaining data";
            return false;
        }
        if (chunk.hasSubchunks) {
            if (!parseChunks(p, p + size, chunk.children, error))
                return false;
        } else {
            chunk.data.assign(p, p + size);
        }
        p += size;
        out.push_back(std::move(chunk));
    }
    return true;
}

void serializeChunks(const std::vector<W3dChunk>& chunks,
                     std::vector<uint8>& out) {
    for (const auto& c : chunks) {
        uint32 size = c.payloadSize();
        writeU32LE(out, c.id);
        writeU32LE(out, c.hasSubchunks ? (size | kSubchunkFlag) : size);
        if (c.hasSubchunks)
            serializeChunks(c.children, out);
        else
            out.insert(out.end(), c.data.begin(), c.data.end());
    }
}

bool readW3DFile(const std::string& path, std::vector<W3dChunk>& outChunks,
                 std::string* error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (error) *error = "cannot open file: " + path;
        return false;
    }
    std::vector<uint8> buf((std::istreambuf_iterator<char>(f)),
                           std::istreambuf_iterator<char>());
    outChunks.clear();
    if (buf.empty())
        return true;
    return parseChunks(buf.data(), buf.data() + buf.size(), outChunks, error);
}

bool writeW3DFile(const std::string& path,
                  const std::vector<W3dChunk>& chunks, std::string* error) {
    std::vector<uint8> buf;
    serializeChunks(chunks, buf);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
        if (error) *error = "cannot open file for writing: " + path;
        return false;
    }
    if (!buf.empty())
        f.write(reinterpret_cast<const char*>(buf.data()),
                static_cast<std::streamsize>(buf.size()));
    return static_cast<bool>(f);
}

} // namespace w3d
