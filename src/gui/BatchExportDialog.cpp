#include "BatchExportDialog.h"

#include "EditPreset.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QIntValidator>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>

namespace gui {

BatchExportDialog::BatchExportDialog(w3d::W3dModel* model,
                                     const w3d::TextureLocator* locator,
                                     QWidget* parent)
    : QDialog(parent), model_(model), locator_(locator) {
    setWindowTitle("Batch Export");
    resize(560, 560);
    auto* root = new QVBoxLayout(this);

    // --- Batch presets (this dialog's own settings) ---
    auto* presetBox = new QGroupBox("Batch Preset", this);
    auto* presetRow = new QHBoxLayout(presetBox);
    batchPreset_ = new QComboBox(presetBox);
    auto* loadBtn = new QPushButton("Load", presetBox);
    auto* saveBtn = new QPushButton("Save", presetBox);
    presetRow->addWidget(batchPreset_, 1);
    presetRow->addWidget(loadBtn);
    presetRow->addWidget(saveBtn);
    root->addWidget(presetBox);

    // --- Output location + base filename ---
    auto* outBox = new QGroupBox("Output", this);
    auto* outCol = new QVBoxLayout(outBox);
    auto* folderRow = new QHBoxLayout();
    outFolder_ = new QLineEdit(outBox);
    auto* browseBtn = new QPushButton("Browse…", outBox);
    folderRow->addWidget(new QLabel("Folder", outBox));
    folderRow->addWidget(outFolder_, 1);
    folderRow->addWidget(browseBtn);
    outCol->addLayout(folderRow);

    auto* baseRow = new QHBoxLayout();
    baseName_ = new QLineEdit(outBox);
    baseRow->addWidget(new QLabel("Base filename", outBox));
    baseRow->addWidget(baseName_, 1);
    outCol->addLayout(baseRow);

    // Noise seed override: blank => each preset keeps its own seed.
    auto* seedRow = new QHBoxLayout();
    seedOverride_ = new QLineEdit(outBox);
    seedOverride_->setValidator(new QIntValidator(0, 2147483647, this));
    seedOverride_->setPlaceholderText("(use preset seed)");
    auto* randBtn = new QPushButton("Random", outBox);
    seedRow->addWidget(new QLabel("Noise seed override", outBox));
    seedRow->addWidget(seedOverride_, 1);
    seedRow->addWidget(randBtn);
    outCol->addLayout(seedRow);

    appendSuffix_ = new QCheckBox("Append to existing suffix", outBox);
    outCol->addWidget(appendSuffix_);
    root->addWidget(outBox);

    // Prefill from the loaded model.
    if (model_) {
        QFileInfo fi(QString::fromStdString(model_->path()));
        outFolder_->setText(fi.absolutePath());
        baseName_->setText(fi.completeBaseName());
    }

    // --- Output entries (suffix + edit preset) ---
    auto* entryBox = new QGroupBox("Output Files", this);
    auto* entryCol = new QVBoxLayout(entryBox);
    auto* hdr = new QHBoxLayout();
    hdr->addWidget(new QLabel("Suffix", entryBox));
    hdr->addWidget(new QLabel("Edit preset", entryBox), 1);
    hdr->addStretch();
    entryCol->addLayout(hdr);

    // Scrollable container so many entries don't blow up the dialog.
    auto* scroll = new QScrollArea(entryBox);
    scroll->setWidgetResizable(true);
    auto* scrollInner = new QWidget(scroll);
    entryLayout_ = new QVBoxLayout(scrollInner);
    entryLayout_->setContentsMargins(0, 0, 0, 0);
    entryLayout_->addStretch(); // keep rows packed to the top
    scroll->setWidget(scrollInner);
    entryCol->addWidget(scroll, 1);

    auto* addBtn = new QPushButton("Add entry", entryBox);
    entryCol->addWidget(addBtn, 0, Qt::AlignLeft);
    root->addWidget(entryBox, 1);

    // --- Options ---
    overwrite_ = new QCheckBox(
        "Overwrite existing files (otherwise confirm each)", this);
    root->addWidget(overwrite_);

    // --- bottom buttons ---
    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* exportBtn = new QPushButton("Save", this);
    auto* closeBtn = new QPushButton("Close", this);
    exportBtn->setDefault(true);
    btnRow->addWidget(exportBtn);
    btnRow->addWidget(closeBtn);
    root->addLayout(btnRow);

    connect(browseBtn, &QPushButton::clicked, this,
            &BatchExportDialog::onBrowseFolder);
    connect(randBtn, &QPushButton::clicked, this, [this] {
        seedOverride_->setText(
            QString::number(QRandomGenerator::global()->bounded(2147483647)));
    });
    connect(addBtn, &QPushButton::clicked, this,
            &BatchExportDialog::onAddEntry);
    connect(loadBtn, &QPushButton::clicked, this,
            &BatchExportDialog::onLoadBatchPreset);
    connect(saveBtn, &QPushButton::clicked, this,
            &BatchExportDialog::onSaveBatchPreset);
    connect(exportBtn, &QPushButton::clicked, this,
            &BatchExportDialog::onExport);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);

    refreshBatchPresetList();
    addEntry(); // start with one empty row
}

QString BatchExportDialog::batchPresetDir() {
    // Portable: batch presets live next to the executable.
    QString d = QCoreApplication::applicationDirPath() + "/batch_presets";
    QDir().mkpath(d);
    return d;
}

void BatchExportDialog::refreshBatchPresetList() {
    batchPreset_->clear();
    QDir d(batchPresetDir());
    for (const auto& fi : d.entryInfoList({"*.json"}, QDir::Files, QDir::Name))
        batchPreset_->addItem(fi.completeBaseName());
}

BatchExportDialog::EntryRow* BatchExportDialog::addEntry(
    const QString& suffix, const QString& presetName) {
    auto* row = new EntryRow();
    row->container = new QWidget();
    auto* h = new QHBoxLayout(row->container);
    h->setContentsMargins(0, 0, 0, 0);

    row->suffix = new QLineEdit(row->container);
    row->suffix->setMaximumWidth(90);
    row->suffix->setText(suffix);
    row->preset = new QComboBox(row->container);
    row->preset->addItems(listEditPresets());
    if (!presetName.isEmpty())
        row->preset->setCurrentText(presetName);
    auto* rm = new QPushButton("✕", row->container);
    rm->setMaximumWidth(28);

    h->addWidget(row->suffix);
    h->addWidget(row->preset, 1);
    h->addWidget(rm);

    // Insert before the trailing stretch.
    entryLayout_->insertWidget(entryLayout_->count() - 1, row->container);
    entries_.push_back(row);

    connect(rm, &QPushButton::clicked, this, [this, row] { removeEntry(row); });
    return row;
}

void BatchExportDialog::removeEntry(EntryRow* row) {
    auto it = std::find(entries_.begin(), entries_.end(), row);
    if (it == entries_.end())
        return;
    entries_.erase(it);
    entryLayout_->removeWidget(row->container);
    row->container->deleteLater();
    delete row;
}

void BatchExportDialog::onAddEntry() { addEntry(); }

void BatchExportDialog::onBrowseFolder() {
    QString start = outFolder_->text();
    QString dir = QFileDialog::getExistingDirectory(this, "Output folder", start);
    if (!dir.isEmpty())
        outFolder_->setText(dir);
}

void BatchExportDialog::onSaveBatchPreset() {
    bool ok = false;
    QString name = QInputDialog::getText(this, "Save batch preset",
                                         "Preset name:", QLineEdit::Normal,
                                         "", &ok);
    if (!ok || name.trimmed().isEmpty())
        return;
    QJsonObject o;
    o["outputFolder"] = outFolder_->text();
    o["baseName"] = baseName_->text();
    o["seedOverride"] = seedOverride_->text();
    o["appendSuffix"] = appendSuffix_->isChecked();
    o["overwrite"] = overwrite_->isChecked();
    QJsonArray arr;
    for (const auto* e : entries_) {
        QJsonObject je;
        je["suffix"] = e->suffix->text();
        je["preset"] = e->preset->currentText();
        arr.append(je);
    }
    o["entries"] = arr;

    QFile f(batchPresetDir() + "/" + name.trimmed() + ".json");
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(o).toJson());
    refreshBatchPresetList();
    batchPreset_->setCurrentText(name.trimmed());
}

void BatchExportDialog::onLoadBatchPreset() {
    QString name = batchPreset_->currentText();
    if (name.isEmpty())
        return;
    QFile f(batchPresetDir() + "/" + name + ".json");
    if (!f.open(QIODevice::ReadOnly))
        return;
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    outFolder_->setText(o.value("outputFolder").toString(outFolder_->text()));
    baseName_->setText(o.value("baseName").toString(baseName_->text()));
    seedOverride_->setText(o.value("seedOverride").toString());
    appendSuffix_->setChecked(o.value("appendSuffix").toBool());
    overwrite_->setChecked(o.value("overwrite").toBool());

    // Rebuild the entry rows.
    while (!entries_.empty())
        removeEntry(entries_.back());
    const QJsonArray arr = o.value("entries").toArray();
    for (const auto& v : arr) {
        QJsonObject je = v.toObject();
        addEntry(je.value("suffix").toString(), je.value("preset").toString());
    }
    if (entries_.empty())
        addEntry();
}

void BatchExportDialog::onExport() {
    if (!model_ || !locator_)
        return;

    const QString folder = outFolder_->text().trimmed();
    if (folder.isEmpty()) {
        QMessageBox::warning(this, "Batch Export", "Choose an output folder.");
        return;
    }
    QDir outDir(folder);
    if (!outDir.exists() && !QDir().mkpath(folder)) {
        QMessageBox::warning(this, "Batch Export",
                             "Output folder does not exist and could not be created.");
        return;
    }
    const QString base = baseName_->text().trimmed();
    if (base.isEmpty()) {
        QMessageBox::warning(this, "Batch Export", "Enter a base filename.");
        return;
    }
    if (entries_.empty()) {
        QMessageBox::warning(this, "Batch Export", "Add at least one output entry.");
        return;
    }

    // Preserve the source file's extension (e.g. .w3d / .W3D).
    const QString srcPath = QString::fromStdString(model_->path());
    QString ext = QFileInfo(srcPath).suffix();
    if (ext.isEmpty())
        ext = "w3d";

    const bool append = appendSuffix_->isChecked();
    bool overwriteAll = overwrite_->isChecked();

    // Optional noise-seed override applied to every entry's preset.
    bool seedOk = false;
    const uint32_t seedValue =
        uint32_t(seedOverride_->text().trimmed().toUInt(&seedOk));

    int written = 0, skipped = 0;
    QStringList errors;

    for (const auto* e : entries_) {
        const QString suffix = e->suffix->text().trimmed();
        const QString presetName = e->preset->currentText();
        if (suffix.isEmpty() || presetName.isEmpty()) {
            ++skipped;
            continue;
        }

        EditPreset preset;
        if (!loadEditPresetFile(presetName, preset)) {
            errors << ("preset not found: " + presetName);
            continue;
        }
        if (seedOk) // non-empty, valid override => force the seed for all files
            preset.noise.seed = seedValue;

        // Build the output name.
        //  append  => glue onto an existing suffix directly: "x_a" + "d" => "x_ad"
        //             (no existing suffix => add a separator: "x" + "d" => "x_d")
        //  replace => swap a trailing "_token" suffix: "x_a" + "d" => "x_d"
        QString outBase;
        const int us = base.lastIndexOf('_');
        if (append) {
            outBase = (us > 0) ? base + suffix : base + "_" + suffix;
        } else {
            outBase = (us > 0 ? base.left(us) : base) + "_" + suffix;
        }
        const QString outPath = outDir.filePath(outBase + "." + ext);

        // W3D name fields are char[16] => 15 chars max. The internal model name
        // must equal the filename stem or the model loads blank/invalid, so a
        // longer stem can't be exported.
        if (outBase.length() > 15) {
            errors << ("name too long (max 15): " + outBase);
            continue;
        }

        if (QFileInfo::exists(outPath) && !overwriteAll) {
            auto btn = QMessageBox::question(
                this, "Overwrite?",
                "File already exists:\n" + outPath + "\n\nOverwrite?",
                QMessageBox::Yes | QMessageBox::YesToAll | QMessageBox::No |
                    QMessageBox::Cancel);
            if (btn == QMessageBox::Cancel)
                break;
            if (btn == QMessageBox::No) {
                ++skipped;
                continue;
            }
            if (btn == QMessageBox::YesToAll)
                overwriteAll = true;
        }

        // Fresh copy from disk per entry: no carry-over, base model untouched.
        w3d::W3dModel m;
        std::string err;
        if (!m.load(model_->path(), &err)) {
            errors << ("load failed for " + outBase + ": " +
                       QString::fromStdString(err));
            continue;
        }
        applyEditPreset(m, *locator_, preset);
        // Match the internal model name to the new filename stem (W3D convention
        // is uppercase) so Generals/W3DView can resolve the exported model.
        m.renameModel(outBase.toUpper().toStdString());
        if (!m.saveAs(outPath.toStdString(), &err)) {
            errors << ("save failed for " + outBase + ": " +
                       QString::fromStdString(err));
            continue;
        }
        ++written;
    }

    QString msg = QString("Exported %1 file(s).").arg(written);
    if (skipped)
        msg += QString(" Skipped %1.").arg(skipped);
    if (!errors.isEmpty())
        msg += "\n\nErrors:\n" + errors.join("\n");
    QMessageBox::information(this, "Batch Export", msg);
}

} // namespace gui
