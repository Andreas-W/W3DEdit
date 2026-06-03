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
    replCol->addWidget(new QLabel("Scheduled replacements:", replBox));
    scheduleList_ = new QListWidget(replBox);
    replCol->addWidget(scheduleList_, 1);
    root->addWidget(replBox, 1);

    // --- Mesh Filters ---
    auto* filterBox = new QGroupBox("Mesh Filters", this);
    auto* filterCol = new QVBoxLayout(filterBox);

    // Noise filter
    noiseEnable_ = new QCheckBox("Noise", filterBox);
    filterCol->addWidget(noiseEnable_);
    auto* noiseForm = new QFormLayout();
    noiseScale_ = new QDoubleSpinBox(filterBox);
    noiseScale_->setRange(0.01, 100000.0);
    noiseScale_->setDecimals(3);
    noiseScale_->setValue(10.0);
    noiseSeed_ = new QSpinBox(filterBox);
    noiseSeed_->setRange(0, 2147483647);
    auto mkDisp = [&]() {
        auto* s = new QDoubleSpinBox(filterBox);
        s->setRange(-100000.0, 100000.0);
        s->setDecimals(3);
        s->setValue(0.0);
        return s;
    };
    noiseDispX_ = mkDisp();
    noiseDispY_ = mkDisp();
    noiseDispZ_ = mkDisp();
    noiseNormalized_ =
        new QCheckBox("Normalize to bounding box", filterBox);
    noiseForm->addRow("Scale", noiseScale_);
    noiseForm->addRow("Seed", noiseSeed_);
    noiseForm->addRow("Displacement X", noiseDispX_);
    noiseForm->addRow("Displacement Y", noiseDispY_);
    noiseForm->addRow("Displacement Z", noiseDispZ_);
    noiseForm->addRow(QString(), noiseNormalized_);
    filterCol->addLayout(noiseForm);

    // Taper Z: reduce noise based on height (Z).
    taperZ_ = new QCheckBox("Taper Z", filterBox);
    filterCol->addWidget(taperZ_);
    auto* taperForm = new QFormLayout();
    auto mkTaper = [&](double def) {
        auto* s = new QDoubleSpinBox(filterBox);
        s->setRange(-100000.0, 100000.0);
        s->setDecimals(3);
        s->setValue(def);
        return s;
    };
    taperStartZ_ = mkTaper(0.0);
    taperEndZ_ = mkTaper(1.0);
    taperAmount_ = mkTaper(0.0);
    taperForm->addRow("Start Z", taperStartZ_);
    taperForm->addRow("End Z", taperEndZ_);
    taperForm->addRow("Amount", taperAmount_);
    filterCol->addLayout(taperForm);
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
    connect(loadBtn, &QPushButton::clicked, this,
            &EditMeshTexturesDialog::onLoadPreset);
    connect(saveBtn, &QPushButton::clicked, this,
            &EditMeshTexturesDialog::onSavePreset);
    connect(applyBtn, &QPushButton::clicked, this,
            &EditMeshTexturesDialog::onApply);
    connect(cancelBtn, &QPushButton::clicked, this,
            &EditMeshTexturesDialog::reject);

    // Noise: live preview on any change.
    connect(noiseEnable_, &QCheckBox::toggled, this,
            &EditMeshTexturesDialog::onNoiseChanged);
    connect(noiseNormalized_, &QCheckBox::toggled, this,
            &EditMeshTexturesDialog::onNoiseChanged);
    auto dblChanged =
        QOverload<double>::of(&QDoubleSpinBox::valueChanged);
    connect(noiseScale_, dblChanged, this, &EditMeshTexturesDialog::onNoiseChanged);
    connect(noiseDispX_, dblChanged, this, &EditMeshTexturesDialog::onNoiseChanged);
    connect(noiseDispY_, dblChanged, this, &EditMeshTexturesDialog::onNoiseChanged);
    connect(noiseDispZ_, dblChanged, this, &EditMeshTexturesDialog::onNoiseChanged);
    connect(noiseSeed_, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &EditMeshTexturesDialog::onNoiseChanged);
    connect(taperZ_, &QCheckBox::toggled, this,
            &EditMeshTexturesDialog::onNoiseChanged);
    connect(taperStartZ_, dblChanged, this, &EditMeshTexturesDialog::onNoiseChanged);
    connect(taperEndZ_, dblChanged, this, &EditMeshTexturesDialog::onNoiseChanged);
    connect(taperAmount_, dblChanged, this, &EditMeshTexturesDialog::onNoiseChanged);

    // Reflect any noise already active on the model.
    noiseEnable_->setChecked(model_ && model_->noiseActive());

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
    recomputeSchedule();
}

void EditMeshTexturesDialog::onNoiseChanged() {
    if (!model_)
        return;
    w3d::W3dModel::NoiseParams np;
    np.enabled = noiseEnable_->isChecked();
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
    model_->applyNoise(np); // enabled=false => clears
    emit previewChanged();
}

void EditMeshTexturesDialog::reject() {
    // Cancel: drop the live noise preview so the model is left untouched.
    if (model_ && model_->noiseActive()) {
        model_->clearNoise();
        emit previewChanged();
    }
    QDialog::reject();
}

void EditMeshTexturesDialog::onApply() {
    appliedCount_ = 0;
    for (const auto& r : schedule_)
        appliedCount_ += model_->renameTexture(r.oldName.toStdString(),
                                                r.newName.toStdString());
    accept();
}

} // namespace gui
