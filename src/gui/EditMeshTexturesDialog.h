// EditMeshTexturesDialog.h — Tools > Edit Mesh/Textures.
// Segments: Presets (save/load all settings to a .json in the settings folder),
// Replace Textures (swap textures to suffixed variants found on disk), and a
// reserved Mesh Filters area. Apply commits; Cancel discards.
#pragma once

#include "TextureLocator.h"
#include "W3dModel.h"

#include <QDialog>
#include <QString>
#include <vector>

class QComboBox;
class QLineEdit;
class QCheckBox;
class QListWidget;

namespace gui {

class EditMeshTexturesDialog : public QDialog {
    Q_OBJECT
public:
    EditMeshTexturesDialog(w3d::W3dModel* model,
                           const w3d::TextureLocator* locator,
                           QWidget* parent = nullptr);

    // Number of TEXTURE_NAME chunks changed by Apply (0 if cancelled).
    int appliedCount() const { return appliedCount_; }

private slots:
    void recomputeSchedule();
    void onSavePreset();
    void onLoadPreset();
    void onApply();

private:
    struct Replacement {
        QString oldName;
        QString newName;
    };

    void refreshPresetList();
    static QString presetDir();

    w3d::W3dModel*             model_;
    const w3d::TextureLocator* locator_;

    QComboBox*   presetCombo_ = nullptr;
    QLineEdit*   suffixEdit_ = nullptr;
    QCheckBox*   replaceCurrentSuffix_ = nullptr;
    QListWidget* scheduleList_ = nullptr;

    std::vector<Replacement> schedule_;
    int appliedCount_ = 0;
};

} // namespace gui
