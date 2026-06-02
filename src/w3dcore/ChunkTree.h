// ChunkTree.h — generic byte-preserving W3D chunk tree.
//
// A W3D file is a flat sequence of chunks. Each chunk header is:
//   uint32 id; uint32 size;
// where the high bit (0x80000000) of `size` means "this chunk contains
// sub-chunks"; the low 31 bits are the payload length in bytes.
//
// We read EVERY chunk verbatim. Leaf chunks keep their raw `data`; container
// chunks keep parsed `children`. Writing re-serializes the tree and recomputes
// all container sizes, so a load->save with no edits is byte-identical. This is
// what makes reading/writing "consistent and complete" for chunks we never
// interpret (emitters, animation, aabtree, ...).
#pragma once

#include "W3dStructs.h"

#include <cstdint>
#include <string>
#include <vector>

namespace w3d {

struct W3dChunk {
    uint32                id = 0;
    bool                  hasSubchunks = false;
    std::vector<uint8>    data;     // payload (leaf chunks only)
    std::vector<W3dChunk> children; // sub-chunks (container chunks only)

    // Serialized payload length (excludes this chunk's own 8-byte header).
    uint32 payloadSize() const;

    // Find the first descendant (depth-first, this level then recurse) chunk
    // with the given id, or nullptr. Non-recursive variant: findChild.
    const W3dChunk* findChild(uint32 chunkId) const;
    W3dChunk*       findChild(uint32 chunkId);
};

// Read an entire .W3D file into a list of top-level chunks.
// Returns false on I/O error or malformed (truncated) chunk structure.
bool readW3DFile(const std::string& path, std::vector<W3dChunk>& outChunks,
                 std::string* error = nullptr);

// Write a list of top-level chunks back out to a .W3D file.
bool writeW3DFile(const std::string& path,
                  const std::vector<W3dChunk>& chunks,
                  std::string* error = nullptr);

// Parse / serialize against in-memory buffers (used by tests and the file I/O).
bool parseChunks(const uint8* begin, const uint8* end,
                 std::vector<W3dChunk>& out, std::string* error);
void serializeChunks(const std::vector<W3dChunk>& chunks,
                     std::vector<uint8>& out);

} // namespace w3d
