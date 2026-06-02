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

    // Skeleton / hierarchy summary. For a skin (SKN) model the skeleton lives
    // in a separate file, referenced by name; for a skeleton (SKL) file the
    // pivots are present here with no meshes.
    const auto& hier = model->hierarchy();
    if (model->hasHLod() || hier.present) {
        auto* skel = new QTreeWidgetItem(this);
        if (hier.present) {
            skel->setText(0, QString("Skeleton: %1")
                                 .arg(QString::fromStdString(hier.name)));
            skel->setText(1, QString("%1 bones (in this file)")
                                 .arg(hier.pivots.size()));
            for (const auto& p : hier.pivots) {
                auto* b = new QTreeWidgetItem(skel);
                b->setText(0, QString::fromStdString(p.name));
                b->setText(1, p.parentIdx == 0xffffffffu
                                  ? "root"
                                  : QString("parent #%1").arg(p.parentIdx));
            }
        } else if (!model->hlodHierarchyName().empty()) {
            skel->setText(
                0, QString("Skeleton: %1")
                       .arg(QString::fromStdString(model->hlodHierarchyName())));
            skel->setText(1, "external file (e.g. *_SKL.w3d)");
        }
    }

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
