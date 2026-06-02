// TextureDecoder.h — decode a texture file (DDS DXT1/3/5 or uncompressed, TGA)
// into a QImage. Returns a null QImage on failure.
#pragma once

#include <QImage>
#include <QString>

namespace gui {

QImage decodeTexture(const QString& path);

} // namespace gui
