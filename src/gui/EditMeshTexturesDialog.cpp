#include "EditMeshTexturesDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace gui {

EditMeshTexturesDialog::EditMeshTexturesDialog(w3d::W3dModel* model,
                                               const w3d::TextureLocator* locator,
                                               QWidget* parent)
    : QDialog(parent), model_(model), locator_(locator) {
    setWindowTitle("Edit Mesh / Textures");
    resize(560, 560);
    auto* root = new QVBoxLayout(this);

    // --- Presets ---
    auto* presetBox = new QGroupBox("Presets", this);
    auto* presetRow = new QHBoxLayout(presetBox);
    presetCombo_ = new QComboBox(presetBox);
    auto* loadBtn = new QPushButton("Load", presetBox);
    auto* saveBtn = new QPushButton("Save", presetBox);
    presetRow->addWidget(presetCombo_, 1);
    presetRow->addWidget(loadBtn);
    presetRow->addWidget(saveBtn);
    root->addWidget(presetBox);

    // --- Replace Textures ---
    auto* replBox = new QGroupBox("Replace Textures", this);
    auto* replCol = new QVBoxLayout(replBox);
    replCol->addWidget(new QLabel(
        "Texture suffixes (comma separated, e.g. \"d, d1, e\"):", replBox));
    suffixEdit_ = new QLineEdit(replBox);
    replCol->addWidget(suffixEdit_);
    replaceCurrentSuffix_ =
        new QCheckBox("Replace current suffix", replBox);
    replCol->addWidget(replaceCurrentSuffix_);
    texPreview_ = new QCheckBox("Preview replacements in 3D view", replBox);
    replCol->addWidget(texPreview_);
    replCol->addWidget(new QLabel("Scheduled replacements:", replBox));
    scheduleList_ = new QListWidget(replBox);
    replCol->addWidget(scheduleList_, 1);
    root->addWidget(replBox, 1);

    // --- Mesh Filters ---
    auto* filterBox = new QGroupBox("Mesh Filters", this);
    auto* filterCol = new QVBoxLayout(filterBox);

    // Noise filter: a checkable group (title checkbox enables it).
    noiseGroup_ = new QGroupBox("Noise", filterBox);
    noiseGroup_->setCheckable(true);
    noiseGroup_->setChecked(false);
    auto* nv = new QVBoxLayout(noiseGroup_);
    nv->setContentsMargins(8, 4, 8, 4);
    nv->setSpacing(4);

    auto mkSpin = [&](double mn, double mx, double def) {
        auto* s = new QDoubleSpinBox(noiseGroup_);
        s->setRange(mn, mx); s->setDecimals(3); s->setValue(def);
        s->setMaximumWidth(80);
        return s;
    };

    // Row: Scale + Seed
    noiseScale_ = mkSpin(0.01, 100000.0, 10.0);
    noiseSeed_ = new QSpinBox(noiseGroup_);
    noiseSeed_->setRange(0, 2147483647);
    noiseSeed_->setMaximumWidth(90);
    auto* r1 = new QHBoxLayout();
    r1->addWidget(new QLabel("Scale", noiseGroup_)); r1->addWidget(noiseScale_);
    r1->addSpacing(8);
    r1->addWidget(new QLabel("Seed", noiseGroup_));  r1->addWidget(noiseSeed_);
    r1->addStretch();
    nv->addLayout(r1);

    // Row: Displacement X Y Z
    noiseDispX_ = mkSpin(-100000.0, 100000.0, 0.0);
    noiseDispY_ = mkSpin(-100000.0, 100000.0, 0.0);
    noiseDispZ_ = mkSpin(-100000.0, 100000.0, 0.0);
    auto* r2 = new QHBoxLayout();
    r2->addWidget(new QLabel("Displace", noiseGroup_));
    r2->addWidget(new QLabel("X", noiseGroup_)); r2->addWidget(noiseDispX_);
    r2->addWidget(new QLabel("Y", noiseGroup_)); r2->addWidget(noiseDispY_);
    r2->addWidget(new QLabel("Z", noiseGroup_)); r2->addWidget(noiseDispZ_);
    r2->addStretch();
    nv->addLayout(r2);

    noiseNormalized_ = new QCheckBox("Normalize to bounding box", noiseGroup_);
    nv->addWidget(noiseNormalized_);

    // Row: Taper Z + Start/End/Amount
    taperZ_ = new QCheckBox("Taper Z", noiseGroup_);
    nv->addWidget(taperZ_);
    taperStartZ_ = mkSpin(-100000.0, 100000.0, 0.0);
    taperEndZ_ = mkSpin(-100000.0, 100000.0, 1.0);
    taperAmount_ = mkSpin(-100000.0, 100000.0, 0.0);
    taperStartZ_->setSingleStep(0.1);
    taperEndZ_->setSingleStep(0.1);
    taperAmount_->setSingleStep(0.1);
    auto* r3 = new QHBoxLayout();
    r3->addWidget(new QLabel("Start", noiseGroup_));  r3->addWidget(taperStartZ_);
    r3->addWidget(new QLabel("End", noiseGroup_));    r3->addWidget(taperEndZ_);
    r3->addWidget(new QLabel("Amount", noiseGroup_)); r3->addWidget(taperAmount_);
    r3->addStretch();
    nv->addLayout(r3);

    filterCol->addWidget(noiseGroup_);

    // Squish filter: global Z stretch + height-faded XY scale (after noise).
    squishGroup_ = new QGroupBox("Squish", filterBox);
    squishGroup_->setCheckable(true);
    squishGroup_->setChecked(false);
    auto* sv = new QVBoxLayout(squishGroup_);
    sv->setContentsMargins(8, 4, 8, 4);
    sv->setSpacing(4);

    auto mkSquishSpin = [&](double def) {
        auto* s = new QDoubleSpinBox(squishGroup_);
        s->setRange(0.001, 100000.0); s->setDecimals(3); s->setValue(def);
        s->setSingleStep(0.1);
        s->setMaximumWidth(80);
        return s;
    };
    squishXY_ = mkSquishSpin(1.0);
    squishZ_ = mkSquishSpin(1.0);
    auto* s1 = new QHBoxLayout();
    s1->addWidget(new QLabel("XY Amount", squishGroup_)); s1->addWidget(squishXY_);
    s1->addSpacing(8);
    s1->addWidget(new QLabel("Z Amount", squishGroup_));  s1->addWidget(squishZ_);
    s1->addStretch();
    sv->addLayout(s1);

    squishCurve_ = new QComboBox(squishGroup_);
    squishCurve_->addItems({"Linear", "Exp", "Log"});
    auto* s2 = new QHBoxLayout();
    s2->addWidget(new QLabel("Falloff", squishGroup_)); s2->addWidget(squishCurve_);
    s2->addStretch();
    sv->addLayout(s2);

    filterCol->addWidget(squishGroup_);
    root->addWidget(filterBox);

    // --- bottom buttons ---
    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* applyBtn = new QPushButton("Apply", this);
    auto* cancelBtn = new QPushButton("Cancel", this);
    applyBtn->setDefault(true);
    btnRow->addWidget(applyBtn);
    btnRow->addWidget(cancelBtn);
    root->addLayout(btnRow);

    connect(suffixEdit_, &QLineEdit::textChanged, this,
            &EditMeshTexturesDialog::recomputeSchedule);
    connect(replaceCurrentSuffix_, &QCheckBox::toggled, this,
            &EditMeshTexturesDialog::recomputeSchedule);
    connect(texPreview_, &QCheckBox::toggled, this,
            &EditMeshTexturesDialog::onTexPreviewToggled);
    connect(loadBtn, &QPushButton::clicked, this,
            &EditMeshTexturesDialog::onLoadPreset);
    connect(saveBtn, &QPushButton::clicked, this,
            &EditMeshTexturesDialog::onSavePreset);
    connect(applyBtn, &QPushButton::clicked, this,
            &EditMeshTexturesDialog::onApply);
    connect(cancelBtn, &QPushButton::clicked, this,
            &EditMeshTexturesDialog::reject);

    // Filters: live preview on any change.
    connect(noiseGroup_, &QGroupBox::toggled, this,
            &EditMeshTexturesDialog::onFilterChanged);
    connect(noiseNormalized_, &QCheckBox::toggled, this,
            &EditMeshTexturesDialog::onFilterChanged);
    auto dblChanged =
        QOverload<double>::of(&QDoubleSpinBox::valueChanged);
    connect(noiseScale_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);
    connect(noiseDispX_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);
    connect(noiseDispY_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);
    connect(noiseDispZ_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);
    connect(noiseSeed_, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &EditMeshTexturesDialog::onFilterChanged);
    connect(taperZ_, &QCheckBox::toggled, this,
            &EditMeshTexturesDialog::onFilterChanged);
    connect(taperStartZ_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);
    connect(taperEndZ_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);
    connect(taperAmount_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);

    connect(squishGroup_, &QGroupBox::toggled, this,
            &EditMeshTexturesDialog::onFilterChanged);
    connect(squishXY_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);
    connect(squishZ_, dblChanged, this, &EditMeshTexturesDialog::onFilterChanged);
    connect(squishCurve_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &EditMeshTexturesDialog::onFilterChanged);

    // Reflect any filters already active on the model.
    if (model_ && model_->filtersActive())
        setFilterGui(model_->lastNoise(), model_->lastSquish());

    refreshPresetList();
    recomputeSchedule();
}

QString EditMeshTexturesDialog::presetDir() {
    QString d = QStandardPaths::writableLocation(
                    QStandardPaths::AppConfigLocation) +
                "/presets";
    QDir().mkpath(d);
    return d;
}

void EditMeshTexturesDialog::refreshPresetList() {
    presetCombo_->clear();
    QDir d(presetDir());
    for (const auto& fi : d.entryInfoList({"*.json"}, QDir::Files, QDir::Name))
        presetCombo_->addItem(fi.completeBaseName());
}

void EditMeshTexturesDialog::recomputeSchedule() {
    // Drop any live preview first so we recompute against the ORIGINAL texture
    // names, not the previewed ones.
    const bool wasPreviewing = texPreviewActive_;
    if (wasPreviewing)
        revertTexPreview();

    schedule_.clear();
    scheduleList_->clear();
    if (!model_ || !locator_)
        return;

    // Parse the suffix list (trimmed, non-empty, order preserved).
    QStringList suffixes;
    for (const QString& part : suffixEdit_->text().split(',')) {
        QString t = part.trimmed();
        if (!t.isEmpty())
            suffixes << t;
    }
    const bool replace = replaceCurrentSuffix_->isChecked();
    if (suffixes.isEmpty() && !replace)
        return; // nothing to do

    auto listed = [&](const QString& tok) {
        for (const QString& s : suffixes)
            if (s.compare(tok, Qt::CaseInsensitive) == 0)
                return true;
        return false;
    };

    for (const auto& nameStd : model_->allTextureNames()) {
        QString name = QString::fromStdString(nameStd);
        QString stem = QFileInfo(name).completeBaseName(); // strips extension

        // Ordered candidate stems to look for on disk.
        std::vector<QString> candidates;
        if (suffixes.isEmpty()) {
            // Empty list + replace => strip the current suffix (any trailing
            // "_token") and use the bare base.
            int us = stem.lastIndexOf('_');
            if (us > 0)
                candidates.push_back(stem.left(us));
        } else {
            for (const QString& s : suffixes) {
                QString rootStem = stem;
                if (replace) {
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

            // Prefer .dds, fall back to .tga; case-insensitive on disk.
            std::string hit =
                locator_->resolveExact((candStem + ".dds").toStdString());
            if (hit.empty())
                hit = locator_->resolveExact((candStem + ".tga").toStdString());
            if (hit.empty())
                continue;

            QString newName =
                QFileInfo(QString::fromStdString(hit)).fileName();
            schedule_.push_back({name, newName});
            scheduleList_->addItem(name + "   →   " + newName);
            break; // first matching candidate wins
        }
    }

    if (schedule_.empty())
        scheduleList_->addItem("(no matching replacement textures found)");

    // Re-apply the live preview for the freshly computed schedule.
    if (wasPreviewing && texPreview_ && texPreview_->isChecked())
        applyTexPreview();
}

void EditMeshTexturesDialog::onSavePreset() {
    bool ok = false;
    QString name = QInputDialog::getText(this, "Save preset", "Preset name:",
                                         QLineEdit::Normal, "", &ok);
    if (!ok || name.trimmed().isEmpty())
        return;
    QJsonObject o;
    o["suffixes"] = suffixEdit_->text();
    o["replaceCurrentSuffix"] = replaceCurrentSuffix_->isChecked();

    const auto n = guiNoise();
    QJsonObject jn;
    jn["enabled"] = n.enabled;
    jn["scale"] = n.scale;
    jn["seed"] = double(n.seed);
    jn["dispX"] = n.dispX;
    jn["dispY"] = n.dispY;
    jn["dispZ"] = n.dispZ;
    jn["normalized"] = n.normalized;
    jn["taperZ"] = n.taperZ;
    jn["taperStartZ"] = n.taperStartZ;
    jn["taperEndZ"] = n.taperEndZ;
    jn["taperAmount"] = n.taperAmount;
    o["noise"] = jn;

    const auto s = guiSquish();
    QJsonObject js;
    js["enabled"] = s.enabled;
    js["xyAmount"] = s.xyAmount;
    js["zAmount"] = s.zAmount;
    js["curve"] = int(s.curve);
    o["squish"] = js;

    QFile f(presetDir() + "/" + name.trimmed() + ".json");
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(o).toJson());
    refreshPresetList();
    presetCombo_->setCurrentText(name.trimmed());
}

void EditMeshTexturesDialog::onLoadPreset() {
    QString name = presetCombo_->currentText();
    if (name.isEmpty())
        return;
    QFile f(presetDir() + "/" + name + ".json");
    if (!f.open(QIODevice::ReadOnly))
        return;
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    suffixEdit_->setText(o.value("suffixes").toString());
    replaceCurrentSuffix_->setChecked(o.value("replaceCurrentSuffix").toBool());

    // Filters: fall back to current GUI values for any missing key (older
    // presets) so a partial file doesn't wipe the user's settings.
    w3d::W3dModel::NoiseParams n = guiNoise();
    if (o.contains("noise")) {
        QJsonObject jn = o.value("noise").toObject();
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
    w3d::W3dModel::SquishParams s = guiSquish();
    if (o.contains("squish")) {
        QJsonObject js = o.value("squish").toObject();
        s.enabled = js.value("enabled").toBool(s.enabled);
        s.xyAmount = float(js.value("xyAmount").toDouble(s.xyAmount));
        s.zAmount = float(js.value("zAmount").toDouble(s.zAmount));
        s.curve = w3d::W3dModel::SquishParams::Curve(
            js.value("curve").toInt(int(s.curve)));
    }
    setFilterGui(n, s); // triggers onFilterChanged -> live preview

    recomputeSchedule();
}

w3d::W3dModel::NoiseParams EditMeshTexturesDialog::guiNoise() const {
    w3d::W3dModel::NoiseParams np;
    np.enabled = noiseGroup_->isChecked();
    np.scale = float(noiseScale_->value());
    np.seed = uint32_t(noiseSeed_->value());
    np.dispX = float(noiseDispX_->value());
    np.dispY = float(noiseDispY_->value());
    np.dispZ = float(noiseDispZ_->value());
    np.normalized = noiseNormalized_->isChecked();
    np.taperZ = taperZ_->isChecked();
    np.taperStartZ = float(taperStartZ_->value());
    np.taperEndZ = float(taperEndZ_->value());
    np.taperAmount = float(taperAmount_->value());
    return np;
}

w3d::W3dModel::SquishParams EditMeshTexturesDialog::guiSquish() const {
    w3d::W3dModel::SquishParams sp;
    sp.enabled = squishGroup_->isChecked();
    sp.xyAmount = float(squishXY_->value());
    sp.zAmount = float(squishZ_->value());
    sp.curve = w3d::W3dModel::SquishParams::Curve(squishCurve_->currentIndex());
    return sp;
}

void EditMeshTexturesDialog::setFilterGui(w3d::W3dModel::NoiseParams n,
                                          w3d::W3dModel::SquishParams s) {
    noiseScale_->setValue(n.scale);
    noiseSeed_->setValue(int(n.seed));
    noiseDispX_->setValue(n.dispX);
    noiseDispY_->setValue(n.dispY);
    noiseDispZ_->setValue(n.dispZ);
    noiseNormalized_->setChecked(n.normalized);
    taperZ_->setChecked(n.taperZ);
    taperStartZ_->setValue(n.taperStartZ);
    taperEndZ_->setValue(n.taperEndZ);
    taperAmount_->setValue(n.taperAmount);
    noiseGroup_->setChecked(n.enabled);

    squishXY_->setValue(s.xyAmount);
    squishZ_->setValue(s.zAmount);
    squishCurve_->setCurrentIndex(int(s.curve));
    squishGroup_->setChecked(s.enabled);
}

void EditMeshTexturesDialog::onFilterChanged() {
    if (!model_)
        return;
    model_->applyFilters(guiNoise(), guiSquish()); // both disabled => clears
    emit previewChanged();
}

void EditMeshTexturesDialog::applyTexPreview() {
    if (!model_)
        return;
    appliedPreview_.clear();
    appliedCount_ = 0;
    for (const auto& r : schedule_) {
        int n = model_->renameTexture(r.oldName.toStdString(),
                                      r.newName.toStdString());
        if (n > 0) { appliedPreview_.push_back(r); appliedCount_ += n; }
    }
    texPreviewActive_ = !appliedPreview_.empty();
    emit previewChanged();
}

void EditMeshTexturesDialog::revertTexPreview() {
    if (!model_ || appliedPreview_.empty()) {
        texPreviewActive_ = false;
        return;
    }
    // Undo in reverse order: rename each new name back to its original.
    for (auto it = appliedPreview_.rbegin(); it != appliedPreview_.rend(); ++it)
        model_->renameTexture(it->newName.toStdString(),
                              it->oldName.toStdString());
    appliedPreview_.clear();
    texPreviewActive_ = false;
    appliedCount_ = 0;
    emit previewChanged();
}

void EditMeshTexturesDialog::onTexPreviewToggled(bool on) {
    if (!model_)
        return;
    revertTexPreview(); // clear any existing preview first
    if (on)
        applyTexPreview();
}

void EditMeshTexturesDialog::reject() {
    // Cancel: drop the live texture + filter previews so the model is untouched.
    if (model_ && texPreviewActive_)
        revertTexPreview(); // emits previewChanged
    if (model_ && model_->filtersActive()) {
        model_->clearFilters();
        emit previewChanged();
    }
    QDialog::reject();
}

void EditMeshTexturesDialog::onApply() {
    // If a live preview is active the renames are already committed in the
    // model; appliedCount_ already holds the chunk count.
    if (texPreviewActive_) {
        accept();
        return;
    }
    appliedCount_ = 0;
    for (const auto& r : schedule_)
        appliedCount_ += model_->renameTexture(r.oldName.toStdString(),
                                                r.newName.toStdString());
    accept();
}

} // namespace gui
