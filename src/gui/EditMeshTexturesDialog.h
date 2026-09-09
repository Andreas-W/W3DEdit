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
class QDoubleSpinBox;
class QSpinBox;
class QGroupBox;

namespace gui {

class EditMeshTexturesDialog : public QDialog {
    Q_OBJECT
public:
    EditMeshTexturesDialog(w3d::W3dModel* model,
                           const w3d::TextureLocator* locator,
                           QWidget* parent = nullptr);

    // Number of TEXTURE_NAME chunks changed by Apply (0 if cancelled).
    int appliedCount() const { return appliedCount_; }

signals:
    // Model geometry changed live (filter preview); refresh the 3D view.
    void previewChanged();

public slots:
    void reject() override; // revert live filter preview before closing

private slots:
    void recomputeSchedule();
    void onSavePreset();
    void onLoadPreset();
    void onApply();
    void onFilterChanged();
    void onTexPreviewToggled(bool on);

private:
    struct Replacement {
        QString oldName;
        QString newName;
    };

    void refreshPresetList();
    void applyTexPreview();  // live-apply scheduled texture renames to the model
    void revertTexPreview(); // undo a live texture-rename preview
    // Read filter parameters from the GUI widgets.
    w3d::W3dModel::NoiseParams  guiNoise() const;
    w3d::W3dModel::SquishParams guiSquish() const;
    // Populate the GUI widgets from filter parameters. Takes copies on purpose:
    // setting widget values fires onFilterChanged, which rewrites the model's
    // lastNoise_/lastSquish_ — a by-reference arg would alias and get clobbered.
    void setFilterGui(w3d::W3dModel::NoiseParams n,
                      w3d::W3dModel::SquishParams s);
    static QString presetDir();

    w3d::W3dModel*             model_;
    const w3d::TextureLocator* locator_;

    QComboBox*   presetCombo_ = nullptr;
    QLineEdit*   suffixEdit_ = nullptr;
    QCheckBox*   replaceCurrentSuffix_ = nullptr;
    QCheckBox*   texPreview_ = nullptr; // live-preview replacements in the 3D view
    QListWidget* scheduleList_ = nullptr;

    // Mesh Filters > Noise
    QGroupBox*      noiseGroup_ = nullptr; // checkable: enables the noise filter
    QDoubleSpinBox* noiseScale_ = nullptr;
    QSpinBox*       noiseSeed_ = nullptr;
    QDoubleSpinBox* noiseDispX_ = nullptr;
    QDoubleSpinBox* noiseDispY_ = nullptr;
    QDoubleSpinBox* noiseDispZ_ = nullptr;
    QCheckBox*      noiseNormalized_ = nullptr;
    QCheckBox*      taperZ_ = nullptr;
    QDoubleSpinBox* taperStartZ_ = nullptr;
    QDoubleSpinBox* taperEndZ_ = nullptr;
    QDoubleSpinBox* taperAmount_ = nullptr;

    // Mesh Filters > Squish (applied after noise)
    QGroupBox*      squishGroup_ = nullptr; // checkable: enables the squish filter
    QDoubleSpinBox* squishXY_ = nullptr;
    QDoubleSpinBox* squishZ_ = nullptr;
    QComboBox*      squishCurve_ = nullptr; // Linear / Exp / Log

    std::vector<Replacement> schedule_;
    std::vector<Replacement> appliedPreview_; // renames currently live in the model
    bool texPreviewActive_ = false;
    int appliedCount_ = 0;
};

} // namespace gui
