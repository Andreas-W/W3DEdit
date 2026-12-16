// GeometrySettingsDialog.h — Tools > Geometry Settings.
// Edits the 3ds Max "W3D Export Settings" that are stored in the file: per-mesh
// MESH_HEADER3.Attributes bits (hide, two-sided, cast shadow, shatterable,
// N-patchable, collision types, geometry type) and SortLevel, plus collision
// box (BOX 0x740) type and collision bits. One row per mesh / box; with several
// rows selected, a change applies to all of them. Clicking a flag column's
// header toggles that flag on the selected rows (all rows if none selected).
// OK writes the changes into the model; Cancel discards them.
#pragma once

#include "W3dModel.h"

#include <QDialog>
#include <vector>

class QTableWidget;
class QTableWidgetItem;

namespace gui {

class GeometrySettingsDialog : public QDialog {
    Q_OBJECT
public:
    // focusMesh: mesh row to select initially (-1: none).
    GeometrySettingsDialog(w3d::W3dModel* model, int focusMesh = -1,
                           QWidget* parent = nullptr);

    // Number of header fields changed by OK (0 if cancelled / nothing changed).
    int appliedCount() const { return appliedCount_; }

public slots:
    void accept() override;

private:
    struct Row {
        bool         isBox = false;
        int          index = 0;  // into model->meshes() or model->boxes()
        w3d::uint32  attr = 0;   // working copy
        w3d::sint32  sort = 0;   // meshes only
    };

    void buildTable();
    void refreshRow(int r); // sync cells (check state, enabled) from rows_[r]
    bool flagApplicable(const Row& row, int col) const;
    void setFlag(int r, int col, bool on);
    void setType(int r, w3d::uint32 type);
    void setSort(int r, int sort);
    std::vector<int> targetRows(int r) const; // r plus the other selected rows
    void onItemChanged(QTableWidgetItem* item);
    void onHeaderClicked(int col);

    w3d::W3dModel* model_;
    QTableWidget* table_ = nullptr;
    std::vector<Row> rows_;
    bool updating_ = false;
    int appliedCount_ = 0;
};

} // namespace gui
