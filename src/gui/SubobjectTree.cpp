#include "SubobjectTree.h"

namespace gui {

SubobjectTree::SubobjectTree(QWidget* parent) : QTreeWidget(parent) {
    setHeaderLabels({"Subobject / Material / Texture", "Detail"});
    setColumnWidth(0, 240);
    connect(this, &QTreeWidget::currentItemChanged, this,
            &SubobjectTree::onCurrentChanged);
}

void SubobjectTree::populate(const w3d::W3dModel* model) {
    clear();
    if (!model)
        return;
    const auto& meshes = model->meshes();
    for (int i = 0; i < int(meshes.size()); ++i) {
        const auto& m = meshes[i];
        auto* meshItem = new QTreeWidgetItem(this);
        meshItem->setText(0, QString::fromStdString(m.name));
        meshItem->setText(1, QString("%1 tris, %2 verts")
                                 .arg(m.numTris)
                                 .arg(m.numVerts));
        meshItem->setData(0, Qt::UserRole, i); // mesh index

        if (!m.materialNames.empty()) {
            auto* matGroup = new QTreeWidgetItem(meshItem);
            matGroup->setText(0, "Materials");
            for (const auto& mat : m.materialNames) {
                auto* it = new QTreeWidgetItem(matGroup);
                it->setText(0, QString::fromStdString(mat));
                it->setData(0, Qt::UserRole, i);
            }
        }
        if (!m.textures.empty()) {
            auto* texGroup = new QTreeWidgetItem(meshItem);
            texGroup->setText(0, "Textures");
            for (const auto& t : m.textures) {
                auto* it = new QTreeWidgetItem(texGroup);
                it->setText(0, QString::fromStdString(t.name));
                it->setData(0, Qt::UserRole, i);
            }
        }
    }
    expandAll();
}

void SubobjectTree::onCurrentChanged(QTreeWidgetItem* cur, QTreeWidgetItem*) {
    if (!cur)
        return;
    QVariant v = cur->data(0, Qt::UserRole);
    if (v.isValid())
        emit meshSelected(v.toInt());
}

} // namespace gui
