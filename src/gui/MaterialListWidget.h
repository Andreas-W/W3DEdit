// MaterialListWidget.h — model-wide list of materials. Each row shows a vertex
// material with the textures paired with it and the objects (meshes) that use
// it. Toggled against the SubobjectTree in the left panel.
#pragma once

#include "W3dModel.h"
#include <QTreeWidget>

namespace gui {

class MaterialListWidget : public QTreeWidget {
    Q_OBJECT
public:
    explicit MaterialListWidget(QWidget* parent = nullptr);
    void populate(const w3d::W3dModel* model);

signals:
    // Emitted when the user double-clicks an object (mesh) name in the list.
    void objectActivated(const QString& meshName);
    // Emitted when the user edits a texture name in the list.
    void textureRenamed(const QString& oldName, const QString& newName);

private slots:
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onItemChanged(QTreeWidgetItem* item, int column);

private:
    bool loading_ = false; // guard so populate() doesn't fire onItemChanged
};

} // namespace gui
