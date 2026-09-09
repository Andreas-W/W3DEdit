// EditPreset.h — the persisted "Mesh/Texture edit" preset: texture-suffix
// replacement settings plus Noise/Squish filter parameters. Shared by the
// Edit Mesh/Textures dialog (interactive) and Batch Export (headless), so the
// two always apply identical operations.
#pragma once

#include "TextureLocator.h"
#include "W3dModel.h"

#include <QString>
#include <QStringList>
#include <string>
#include <utility>
#include <vector>

class QJsonObject;

namespace gui {

struct EditPreset {
    QString suffixes;                       // comma-separated, e.g. "d, d1, e"
    bool    replaceCurrentSuffix = false;
    w3d::W3dModel::NoiseParams  noise;
    w3d::W3dModel::SquishParams squish;

    QJsonObject toJson() const;
    // Parse from JSON; any missing key keeps the value from `defaults`.
    static EditPreset fromJson(const QJsonObject& o,
                               const EditPreset& defaults = EditPreset());
};

// Folder where edit presets are stored (AppConfig/presets).
QString      editPresetDir();
QStringList  listEditPresets();                          // base names, sorted
bool         loadEditPresetFile(const QString& name, EditPreset& out);
bool         saveEditPresetFile(const QString& name, const EditPreset& p);

// Texture replacements (oldFullName -> newFileName) the suffix settings would
// produce for `m`, resolving candidates on disk via `loc`. Same algorithm the
// Edit dialog previews.
std::vector<std::pair<std::string, std::string>>
computeTextureReplacements(const w3d::W3dModel& m, const w3d::TextureLocator& loc,
                           const QString& suffixesCsv, bool replaceCurrentSuffix);

// Apply a whole preset to `m` in place: texture renames first, then mesh
// filters (noise, then squish). Operates only on `m`.
void applyEditPreset(w3d::W3dModel& m, const w3d::TextureLocator& loc,
                     const EditPreset& p);

} // namespace gui
