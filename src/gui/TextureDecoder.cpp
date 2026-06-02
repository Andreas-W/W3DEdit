#include "TextureDecoder.h"

#include <QFile>
#include <cstdint>
#include <cstring>
#include <vector>

namespace gui {
namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;

// ---- DDS --------------------------------------------------------------------
constexpr u32 kDDSMagic = 0x20534444; // 'DDS '
constexpr u32 DDPF_FOURCC = 0x4;
constexpr u32 DDPF_RGB = 0x40;

u32 rd32(const u8* p) {
    return u32(p[0]) | (u32(p[1]) << 8) | (u32(p[2]) << 16) | (u32(p[3]) << 24);
}

// Decode a single DXT (BC1/2/3) 4x4 block into RGBA pixels.
void decodeDXTBlock(const u8* block, u32* out, int outStride, int bw, int bh,
                    int fourcc /*1,3,5*/) {
    const u8* colorBlock = block + (fourcc == 1 ? 0 : 8);
    u32 c0 = block[(fourcc == 1 ? 0 : 8) + 0] |
             (block[(fourcc == 1 ? 0 : 8) + 1] << 8);
    u32 c1 = block[(fourcc == 1 ? 0 : 8) + 2] |
             (block[(fourcc == 1 ? 0 : 8) + 3] << 8);
    auto expand = [](u32 c, u8& r, u8& g, u8& b) {
        r = u8(((c >> 11) & 0x1f) * 255 / 31);
        g = u8(((c >> 5) & 0x3f) * 255 / 63);
        b = u8((c & 0x1f) * 255 / 31);
    };
    u8 r[4], g[4], b[4];
    expand(c0, r[0], g[0], b[0]);
    expand(c1, r[1], g[1], b[1]);
    if (fourcc == 1 && c0 <= c1) {
        r[2] = (r[0] + r[1]) / 2; g[2] = (g[0] + g[1]) / 2; b[2] = (b[0] + b[1]) / 2;
        r[3] = g[3] = b[3] = 0; // transparent in 1-bit-alpha mode
    } else {
        r[2] = (2 * r[0] + r[1]) / 3; g[2] = (2 * g[0] + g[1]) / 3; b[2] = (2 * b[0] + b[1]) / 3;
        r[3] = (r[0] + 2 * r[1]) / 3; g[3] = (g[0] + 2 * g[1]) / 3; b[3] = (b[0] + 2 * b[1]) / 3;
    }
    u32 bits = rd32(colorBlock + 4);

    // Alpha
    u8 alpha[16];
    if (fourcc == 3) { // BC2: 4-bit explicit alpha
        for (int i = 0; i < 16; ++i) {
            u8 a = (block[i / 2] >> ((i & 1) * 4)) & 0xf;
            alpha[i] = u8(a * 17);
        }
    } else if (fourcc == 5) { // BC3: interpolated alpha
        u8 a0 = block[0], a1 = block[1];
        u8 av[8];
        av[0] = a0; av[1] = a1;
        if (a0 > a1) {
            for (int i = 1; i < 7; ++i)
                av[i + 1] = u8(((7 - i) * a0 + i * a1) / 7);
        } else {
            for (int i = 1; i < 5; ++i)
                av[i + 1] = u8(((5 - i) * a0 + i * a1) / 5);
            av[6] = 0; av[7] = 255;
        }
        std::uint64_t abits = 0;
        for (int i = 0; i < 6; ++i)
            abits |= std::uint64_t(block[2 + i]) << (8 * i);
        for (int i = 0; i < 16; ++i)
            alpha[i] = av[(abits >> (3 * i)) & 0x7];
    } else {
        for (int i = 0; i < 16; ++i) alpha[i] = 255;
    }

    for (int y = 0; y < bh; ++y)
        for (int x = 0; x < bw; ++x) {
            int idx = y * 4 + x;
            u32 sel = (bits >> (2 * idx)) & 0x3;
            u8 a = (fourcc == 1 && c0 <= c1 && sel == 3) ? 0 : alpha[idx];
            out[y * outStride + x] =
                (u32(a) << 24) | (u32(r[sel]) << 16) | (u32(g[sel]) << 8) | b[sel];
        }
}

QImage decodeDDS(const std::vector<u8>& d) {
    if (d.size() < 128 || rd32(d.data()) != kDDSMagic)
        return {};
    const u8* h = d.data() + 4; // DDS_HEADER (124 bytes)
    u32 height = rd32(h + 8);
    u32 width = rd32(h + 12);
    const u8* pf = h + 72; // DDS_PIXELFORMAT
    u32 pfFlags = rd32(pf + 4);
    u32 fourCC = rd32(pf + 8);
    const u8* data = d.data() + 128;
    size_t avail = d.size() - 128;

    QImage img(int(width), int(height), QImage::Format_ARGB32);
    if (img.isNull())
        return {};

    if (pfFlags & DDPF_FOURCC) {
        int fc = 0;
        if (fourCC == 0x31545844) fc = 1;      // 'DXT1'
        else if (fourCC == 0x33545844) fc = 3; // 'DXT3'
        else if (fourCC == 0x35545844) fc = 5; // 'DXT5'
        else return {};                        // unsupported (DX10/etc.)
        int blockBytes = (fc == 1) ? 8 : 16;
        const u8* p = data;
        for (u32 by = 0; by < height; by += 4)
            for (u32 bx = 0; bx < width; bx += 4) {
                if (size_t(p - data) + blockBytes > avail)
                    return img;
                u32 tmp[16];
                int bw = int(std::min<u32>(4, width - bx));
                int bh = int(std::min<u32>(4, height - by));
                decodeDXTBlock(p, tmp, 4, bw, bh, fc);
                for (int y = 0; y < bh; ++y)
                    for (int x = 0; x < bw; ++x)
                        img.setPixel(int(bx + x), int(by + y), tmp[y * 4 + x]);
                p += blockBytes;
            }
        return img;
    }
    if (pfFlags & DDPF_RGB) {
        u32 bitCount = rd32(pf + 16);
        int bpp = int(bitCount / 8);
        if (bpp < 3) return {};
        for (u32 y = 0; y < height; ++y)
            for (u32 x = 0; x < width; ++x) {
                size_t off = size_t(y * width + x) * bpp;
                if (off + bpp > avail) return img;
                const u8* px = data + off; // DDS RGB stored as B,G,R(,A)
                u8 a = (bpp == 4) ? px[3] : 255;
                img.setPixel(int(x), int(y),
                             (u32(a) << 24) | (u32(px[2]) << 16) |
                                 (u32(px[1]) << 8) | px[0]);
            }
        return img;
    }
    return {};
}

// ---- TGA --------------------------------------------------------------------
QImage decodeTGA(const std::vector<u8>& d) {
    if (d.size() < 18)
        return {};
    u8 idLen = d[0];
    u8 cmType = d[1];
    u8 imgType = d[2]; // 2=uncompressed truecolor, 10=RLE truecolor
    u32 width = d[12] | (d[13] << 8);
    u32 height = d[14] | (d[15] << 8);
    u8 bpp = d[16];
    u8 desc = d[17];
    if (cmType != 0 || (imgType != 2 && imgType != 10))
        return {};
    if (bpp != 24 && bpp != 32)
        return {};
    int bytes = bpp / 8;
    size_t off = 18 + idLen;
    bool topDown = (desc & 0x20) != 0;

    QImage img(int(width), int(height), QImage::Format_ARGB32);
    if (img.isNull())
        return {};

    std::vector<u8> pixels(size_t(width) * height * bytes);
    if (imgType == 2) {
        if (off + pixels.size() > d.size()) return {};
        std::memcpy(pixels.data(), d.data() + off, pixels.size());
    } else { // RLE
        size_t out = 0, p = off;
        size_t total = size_t(width) * height;
        size_t done = 0;
        while (done < total && p < d.size()) {
            u8 packet = d[p++];
            int count = (packet & 0x7f) + 1;
            if (packet & 0x80) { // run-length
                if (p + bytes > d.size()) break;
                for (int i = 0; i < count && done < total; ++i, ++done) {
                    std::memcpy(&pixels[out], &d[p], bytes);
                    out += bytes;
                }
                p += bytes;
            } else { // raw
                for (int i = 0; i < count && done < total; ++i, ++done) {
                    if (p + bytes > d.size()) break;
                    std::memcpy(&pixels[out], &d[p], bytes);
                    out += bytes; p += bytes;
                }
            }
        }
    }

    for (u32 y = 0; y < height; ++y) {
        u32 srcRow = topDown ? y : (height - 1 - y);
        for (u32 x = 0; x < width; ++x) {
            const u8* px = &pixels[(size_t(srcRow) * width + x) * bytes];
            u8 a = (bytes == 4) ? px[3] : 255;
            img.setPixel(int(x), int(y), // TGA is BGRA
                         (u32(a) << 24) | (u32(px[2]) << 16) |
                             (u32(px[1]) << 8) | px[0]);
        }
    }
    return img;
}

} // namespace

QImage decodeTexture(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QByteArray ba = f.readAll();
    std::vector<u8> d(ba.begin(), ba.end());

    QString lower = path.toLower();
    if (lower.endsWith(".dds")) {
        QImage img = decodeDDS(d);
        if (!img.isNull()) return img;
    } else if (lower.endsWith(".tga")) {
        QImage img = decodeTGA(d);
        if (!img.isNull()) return img;
    }
    // Fallback: let Qt try (png/bmp/jpg, or tga via plugin).
    QImage img;
    if (img.loadFromData(ba))
        return img;
    // Last resort: sniff by magic.
    if (d.size() >= 4 && rd32(d.data()) == kDDSMagic)
        return decodeDDS(d);
    return decodeTGA(d);
}

} // namespace gui
