// SubobjectTree.h — left panel: lists each mesh subobject with its materials
// and texture names as child rows. Emits meshSelected when a mesh row is picked.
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

private slots:
    void onCurrentChanged(QTreeWidgetItem* cur, QTreeWidgetItem* prev);
};

} // namespace gui
