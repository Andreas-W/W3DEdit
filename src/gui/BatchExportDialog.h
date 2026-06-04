// BatchExportDialog.h — Tools > Batch Export. Produces several edited copies of
// the currently loaded model in one go: each list entry pairs a filename suffix
// with a Mesh/Texture edit preset; on Save every entry is applied to a fresh
// copy of the base file (the loaded model is never modified) and written out.
#pragma once

#include "TextureLocator.h"
#include "W3dModel.h"

#include <QDialog>
#include <QString>
#include <vector>

class QLineEdit;
class QCheckBox;
class QComboBox;
class QVBoxLayout;

namespace gui {

class BatchExportDialog : public QDialog {
    Q_OBJECT
public:
    BatchExportDialog(w3d::W3dModel* model,
                      const w3d::TextureLocator* locator,
                      QWidget* parent = nullptr);

private slots:
    void onBrowseFolder();
    void onAddEntry();
    void onSaveBatchPreset();
    void onLoadBatchPreset();
    void onExport();

private:
    struct EntryRow {
        QWidget*   container = nullptr;
        QLineEdit* suffix = nullptr;
        QComboBox* preset = nullptr;
    };
    EntryRow* addEntry(const QString& suffix = QString(),
                       const QString& presetName = QString());
    void removeEntry(EntryRow* row);
    void refreshBatchPresetList();
    static QString batchPresetDir();

    w3d::W3dModel*             model_;
    const w3d::TextureLocator* locator_;

    QLineEdit*   outFolder_ = nullptr;
    QLineEdit*   baseName_ = nullptr;
    QLineEdit*   seedOverride_ = nullptr; // empty => use each preset's own seed
    QComboBox*   batchPreset_ = nullptr;
    QVBoxLayout* entryLayout_ = nullptr; // holds the dynamic entry rows
    QCheckBox*   appendSuffix_ = nullptr;
    QCheckBox*   overwrite_ = nullptr;

    std::vector<EntryRow*> entries_;
};

} // namespace gui
