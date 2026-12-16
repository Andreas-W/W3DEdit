#include "SubobjectTree.h"

#include <QKeySequence>
#include <QMenu>

namespace gui {

// Roles marking a row as renameable. Qt::UserRole already carries the mesh
// index used for selection (it is set on the material/texture child rows too),
// so the rename data lives in its own roles.
static constexpr int kKindRole = Qt::UserRole + 1;  // kKindMesh / kKindBone
static constexpr int kIndexRole = Qt::UserRole + 2; // mesh or pivot index
static constexpr int kOrigRole = Qt::UserRole + 3;  // name before the edit

static constexpr int kKindMesh = 0;
static constexpr int kKindBone = 1;

SubobjectTree::SubobjectTree(QWidget* parent) : QTreeWidget(parent) {
    setHeaderLabels({"Subobject / Material / Texture", "Detail"});
    setColumnWidth(0, 240);
    setEditTriggers(QAbstractItemView::DoubleClicked |
                    QAbstractItemView::EditKeyPressed);
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QTreeWidget::currentItemChanged, this,
            &SubobjectTree::onCurrentChanged);
    connect(this, &QTreeWidget::itemChanged, this,
            &SubobjectTree::onItemChanged);
    connect(this, &QWidget::customContextMenuRequested, this,
            [this](const QPoint& pos) {
                QTreeWidgetItem* item = itemAt(pos);
                if (!item || !item->data(0, kKindRole).isValid())
                    return;
                QMenu menu(this);
                bool bone = item->data(0, kKindRole).toInt() == kKindBone;
                menu.addAction(bone ? "Rename bone…" : "Rename object…", this,
                               &SubobjectTree::renameCurrentItem);
                if (!bone) {
                    int mesh = item->data(0, kIndexRole).toInt();
                    menu.addAction("Geometry settings…", this, [this, mesh] {
                        emit geometrySettingsRequested(mesh);
                    });
                }
                setCurrentItem(item);
                menu.exec(viewport()->mapToGlobal(pos));
            });
}

void SubobjectTree::renameCurrentItem() {
    if (QTreeWidgetItem* it = currentItem())
        if (it->data(0, kKindRole).isValid())
            editItem(it, 0);
}

void SubobjectTree::populate(const w3d::W3dModel* model) {
    loading_ = true;
    clear();
    if (!model) {
        loading_ = false;
        return;
    }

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
            for (int b = 0; b < int(hier.pivots.size()); ++b) {
                const auto& p = hier.pivots[b];
                auto* item = new QTreeWidgetItem(skel);
                QString name = QString::fromStdString(p.name);
                item->setText(0, name);
                item->setText(1, p.parentIdx == 0xffffffffu
                                     ? "root"
                                     : QString("parent #%1").arg(p.parentIdx));
                item->setData(0, kKindRole, kKindBone);
                item->setData(0, kIndexRole, b);
                item->setData(0, kOrigRole, name);
                item->setFlags(item->flags() | Qt::ItemIsEditable);
                item->setToolTip(0, "Double-click or F2 to rename this bone. "
                                    "Meshes, skin weights and animations "
                                    "reference bones by index, so they follow "
                                    "the rename.");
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
        QString name = QString::fromStdString(m.name);
        meshItem->setText(0, name);
        // Detail: size plus the notable stored export settings.
        QStringList tags;
        if (m.attributes & w3d::W3D_MESH_FLAG_HIDDEN) tags << "hidden";
        if (m.attributes & w3d::W3D_MESH_FLAG_TWO_SIDED) tags << "2-sided";
        if (m.attributes & w3d::W3D_MESH_FLAG_CAST_SHADOW) tags << "shadow";
        switch (m.attributes & w3d::W3D_MESH_FLAG_GEOMETRY_TYPE_MASK) {
        case w3d::W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ALIGNED: tags << "cam-aligned"; break;
        case w3d::W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ORIENTED: tags << "cam-oriented"; break;
        default: break;
        }
        if (m.attributes & w3d::W3D_MESH_FLAG_COLLISION_TYPE_MASK) tags << "collision";
        QString detail = QString("%1 tris, %2 verts").arg(m.numTris).arg(m.numVerts);
        if (!tags.isEmpty())
            detail += " · " + tags.join(", ");
        meshItem->setText(1, detail);
        meshItem->setData(0, Qt::UserRole, i); // mesh index (selection)
        meshItem->setData(0, kKindRole, kKindMesh);
        meshItem->setData(0, kIndexRole, i);
        meshItem->setData(0, kOrigRole, name);
        meshItem->setFlags(meshItem->flags() | Qt::ItemIsEditable);
        meshItem->setToolTip(0, "Double-click or F2 to rename this object. The "
                                "HLOD sub-object entry is updated too, so the "
                                "mesh keeps its bone attachment.");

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
    loading_ = false;
}

void SubobjectTree::onCurrentChanged(QTreeWidgetItem* cur, QTreeWidgetItem*) {
    if (!cur)
        return;
    QVariant v = cur->data(0, Qt::UserRole);
    if (v.isValid())
        emit meshSelected(v.toInt());
}

void SubobjectTree::onItemChanged(QTreeWidgetItem* item, int column) {
    if (loading_ || column != 0 || !item)
        return;
    QVariant kind = item->data(0, kKindRole);
    if (!kind.isValid())
        return; // not a renameable row
    QString oldName = item->data(0, kOrigRole).toString();
    QString newName = item->text(0).trimmed();
    if (newName.isEmpty() || newName == oldName) {
        if (newName != oldName) { // reverting an emptied edit
            loading_ = true;
            item->setText(0, oldName);
            loading_ = false;
        }
        return;
    }
    // The controller re-populates the tree from the model afterwards, so the
    // row is refreshed (or reverted) from the authoritative state either way.
    int index = item->data(0, kIndexRole).toInt();
    if (kind.toInt() == kKindBone)
        emit boneRenamed(index, newName);
    else
        emit meshRenamed(index, newName);
}

} // namespace gui
