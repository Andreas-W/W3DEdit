#include "EditPreset.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace gui {

QJsonObject EditPreset::toJson() const {
    QJsonObject o;
    o["suffixes"] = suffixes;
    o["replaceCurrentSuffix"] = replaceCurrentSuffix;

    QJsonObject jn;
    jn["enabled"] = noise.enabled;
    jn["scale"] = noise.scale;
    jn["seed"] = double(noise.seed);
    jn["dispX"] = noise.dispX;
    jn["dispY"] = noise.dispY;
    jn["dispZ"] = noise.dispZ;
    jn["normalized"] = noise.normalized;
    jn["taperZ"] = noise.taperZ;
    jn["taperStartZ"] = noise.taperStartZ;
    jn["taperEndZ"] = noise.taperEndZ;
    jn["taperAmount"] = noise.taperAmount;
    o["noise"] = jn;

    QJsonObject js;
    js["enabled"] = squish.enabled;
    js["xyAmount"] = squish.xyAmount;
    js["zAmount"] = squish.zAmount;
    js["curve"] = int(squish.curve);
    o["squish"] = js;
    return o;
}

EditPreset EditPreset::fromJson(const QJsonObject& o, const EditPreset& defaults) {
    EditPreset p = defaults;
    p.suffixes = o.value("suffixes").toString(p.suffixes);
    p.replaceCurrentSuffix =
        o.value("replaceCurrentSuffix").toBool(p.replaceCurrentSuffix);

    if (o.contains("noise")) {
        QJsonObject jn = o.value("noise").toObject();
        auto& n = p.noise;
        n.enabled = jn.value("enabled").toBool(n.enabled);
        n.scale = float(jn.value("scale").toDouble(n.scale));
        n.seed = uint32_t(jn.value("seed").toDouble(n.seed));
        n.dispX = float(jn.value("dispX").toDouble(n.dispX));
        n.dispY = float(jn.value("dispY").toDouble(n.dispY));
        n.dispZ = float(jn.value("dispZ").toDouble(n.dispZ));
        n.normalized = jn.value("normalized").toBool(n.normalized);
        n.taperZ = jn.value("taperZ").toBool(n.taperZ);
        n.taperStartZ = float(jn.value("taperStartZ").toDouble(n.taperStartZ));
        n.taperEndZ = float(jn.value("taperEndZ").toDouble(n.taperEndZ));
        n.taperAmount = float(jn.value("taperAmount").toDouble(n.taperAmount));
    }
    if (o.contains("squish")) {
        QJsonObject js = o.value("squish").toObject();
        auto& s = p.squish;
        s.enabled = js.value("enabled").toBool(s.enabled);
        s.xyAmount = float(js.value("xyAmount").toDouble(s.xyAmount));
        s.zAmount = float(js.value("zAmount").toDouble(s.zAmount));
        s.curve = w3d::W3dModel::SquishParams::Curve(
            js.value("curve").toInt(int(s.curve)));
    }
    return p;
}

QString editPresetDir() {
    QString d = QStandardPaths::writableLocation(
                    QStandardPaths::AppConfigLocation) +
                "/presets";
    QDir().mkpath(d);
    return d;
}

QStringList listEditPresets() {
    QStringList out;
    QDir d(editPresetDir());
    for (const auto& fi : d.entryInfoList({"*.json"}, QDir::Files, QDir::Name))
        out << fi.completeBaseName();
    return out;
}

bool loadEditPresetFile(const QString& name, EditPreset& out) {
    if (name.isEmpty())
        return false;
    QFile f(editPresetDir() + "/" + name + ".json");
    if (!f.open(QIODevice::ReadOnly))
        return false;
    // Keep `out`'s incoming values as fallback for any key the file omits.
    out = EditPreset::fromJson(QJsonDocument::fromJson(f.readAll()).object(), out);
    return true;
}

bool saveEditPresetFile(const QString& name, const EditPreset& p) {
    if (name.isEmpty())
        return false;
    QFile f(editPresetDir() + "/" + name + ".json");
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(QJsonDocument(p.toJson()).toJson());
    return true;
}

std::vector<std::pair<std::string, std::string>>
computeTextureReplacements(const w3d::W3dModel& m, const w3d::TextureLocator& loc,
                           const QString& suffixesCsv, bool replaceCurrentSuffix) {
    std::vector<std::pair<std::string, std::string>> out;

    QStringList suffixes;
    for (const QString& part : suffixesCsv.split(',')) {
        QString t = part.trimmed();
        if (!t.isEmpty())
            suffixes << t;
    }
    if (suffixes.isEmpty() && !replaceCurrentSuffix)
        return out; // nothing to do

    auto listed = [&](const QString& tok) {
        for (const QString& s : suffixes)
            if (s.compare(tok, Qt::CaseInsensitive) == 0)
                return true;
        return false;
    };

    for (const auto& nameStd : m.allTextureNames()) {
        QString name = QString::fromStdString(nameStd);
        QString stem = QFileInfo(name).completeBaseName(); // strips extension

        std::vector<QString> candidates;
        if (suffixes.isEmpty()) {
            // Empty list + replace => strip the current suffix (trailing "_token").
            int us = stem.lastIndexOf('_');
            if (us > 0)
                candidates.push_back(stem.left(us));
        } else {
            for (const QString& s : suffixes) {
                QString rootStem = stem;
                if (replaceCurrentSuffix) {
                    int us = stem.lastIndexOf('_');
                    if (us > 0 && listed(stem.mid(us + 1)))
                        rootStem = stem.left(us);
                }
                candidates.push_back(rootStem + "_" + s);
            }
        }

        for (const QString& candStem : candidates) {
            if (candStem.compare(stem, Qt::CaseInsensitive) == 0)
                continue; // already this variant

            std::string hit = loc.resolveExact((candStem + ".dds").toStdString());
            if (hit.empty())
                hit = loc.resolveExact((candStem + ".tga").toStdString());
            if (hit.empty())
                continue;

            QString newName = QFileInfo(QString::fromStdString(hit)).fileName();
            out.emplace_back(name.toStdString(), newName.toStdString());
            break; // first matching candidate wins
        }
    }
    return out;
}

void applyEditPreset(w3d::W3dModel& m, const w3d::TextureLocator& loc,
                     const EditPreset& p) {
    for (const auto& [oldName, newName] :
         computeTextureReplacements(m, loc, p.suffixes, p.replaceCurrentSuffix))
        m.renameTexture(oldName, newName);
    m.applyFilters(p.noise, p.squish); // both disabled => no-op
}

} // namespace gui
