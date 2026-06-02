#include "MaterialListWidget.h"

namespace gui {

// Role marking a row as an object (mesh) name the user can activate.
static constexpr int kObjectRole = Qt::UserRole + 1;
// Role holding a texture item's original name (to detect an edit).
static constexpr int kTexRole = Qt::UserRole + 2;

MaterialListWidget::MaterialListWidget(QWidget* parent) : QTreeWidget(parent) {
    setHeaderLabels({"Material / Texture / Object", "Detail"});
    setColumnWidth(0, 240);
    setEditTriggers(QAbstractItemView::DoubleClicked |
                    QAbstractItemView::EditKeyPressed);
    connect(this, &QTreeWidget::itemDoubleClicked, this,
            &MaterialListWidget::onItemDoubleClicked);
    connect(this, &QTreeWidget::itemChanged, this,
            &MaterialListWidget::onItemChanged);
}

void MaterialListWidget::populate(const w3d::W3dModel* model) {
    loading_ = true;
    clear();
    if (!model) {
        loading_ = false;
        return;
    }
    for (const auto& mat : model->materialList()) {
        auto* matItem = new QTreeWidgetItem(this);
        matItem->setText(0, QString::fromStdString(mat.name));
        matItem->setText(1, QString("%1 texture(s), %2 object(s)")
                                .arg(mat.textures.size())
                                .arg(mat.objects.size()));

        auto* texGroup = new QTreeWidgetItem(matItem);
        texGroup->setText(0, "Textures");
        if (mat.textures.empty()) {
            auto* it = new QTreeWidgetItem(texGroup);
            it->setText(0, "(none)");
        }
        for (const auto& t : mat.textures) {
            auto* it = new QTreeWidgetItem(texGroup);
            QString name = QString::fromStdString(t);
            it->setText(0, name);
            it->setText(1, "(double-click to rename)");
            it->setData(0, kTexRole, name);          // original name
            it->setFlags(it->flags() | Qt::ItemIsEditable);
        }

        auto* objGroup = new QTreeWidgetItem(matItem);
        objGroup->setText(0, "Used by");
        for (const auto& o : mat.objects) {
            auto* it = new QTreeWidgetItem(objGroup);
            it->setText(0, QString::fromStdString(o));
            it->setData(0, kObjectRole, QString::fromStdString(o));
        }
    }
    expandToDepth(0);
    loading_ = false;
}

void MaterialListWidget::onItemDoubleClicked(QTreeWidgetItem* item, int) {
    if (!item) return;
    QVariant v = item->data(0, kObjectRole);
    if (v.isValid())
        emit objectActivated(v.toString());
}

void MaterialListWidget::onItemChanged(QTreeWidgetItem* item, int column) {
    if (loading_ || column != 0 || !item)
        return;
    QVariant orig = item->data(0, kTexRole);
    if (!orig.isValid())
        return; // not a texture row
    QString oldName = orig.toString();
    QString newName = item->text(0);
    if (newName.isEmpty() || newName == oldName) {
        if (newName.isEmpty()) item->setText(0, oldName); // revert empty edits
        return;
    }
    // The model rename is global by old name; the list will be repopulated by
    // the controller, so we don't need to update this item in place.
    emit textureRenamed(oldName, newName);
}

} // namespace gui
