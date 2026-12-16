// SubobjectTree.h — left panel: lists each mesh subobject with its materials
// and texture names as child rows, plus the skeleton's bones. Emits
// meshSelected when a mesh row is picked. Mesh and bone rows are renameable
// in place (double-click / F2), which emits meshRenamed / boneRenamed.
#pragma once

#include "W3dModel.h"
#include <QTreeWidget>

namespace gui {

class SubobjectTree : public QTreeWidget {
    Q_OBJECT
public:
    explicit SubobjectTree(QWidget* parent = nullptr);
    void populate(const w3d::W3dModel* model);

signals:
    void meshSelected(int meshIndex);
    // In-place rename of a mesh (index into model->meshes()).
    void meshRenamed(int meshIndex, const QString& newName);
    // In-place rename of a bone (index into model->hierarchy().pivots).
    void boneRenamed(int pivotIndex, const QString& newName);
    // Context menu "Geometry settings…" on a mesh row.
    void geometrySettingsRequested(int meshIndex);

private slots:
    void onCurrentChanged(QTreeWidgetItem* cur, QTreeWidgetItem* prev);
    void onItemChanged(QTreeWidgetItem* item, int column);

private:
    void renameCurrentItem();

    bool loading_ = false; // guard so populate() doesn't fire onItemChanged
};

} // namespace gui
