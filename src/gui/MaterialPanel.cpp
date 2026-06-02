#include "MaterialPanel.h"

#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

namespace gui {

MaterialPanel::MaterialPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    header_ = new QLabel("No subobject selected", this);
    table_ = new QTableWidget(this);
    table_->setColumnCount(4);
    table_->setHorizontalHeaderLabels(
        {"Texture name (editable)", "Used in", "Status", "Resolved path"});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setEditTriggers(QAbstractItemView::DoubleClicked |
                            QAbstractItemView::SelectedClicked);
    layout->addWidget(header_);
    layout->addWidget(table_);

    connect(table_, &QTableWidget::cellChanged, this,
            &MaterialPanel::onItemChanged);
}

void MaterialPanel::setContext(const w3d::W3dModel* model,
                               const w3d::TextureLocator* locator) {
    model_ = model;
    locator_ = locator;
    meshIndex_ = -1;
    refresh();
}

void MaterialPanel::showMesh(int meshIndex) {
    meshIndex_ = meshIndex;
    refresh();
}

void MaterialPanel::refresh() {
    loading_ = true;
    table_->setRowCount(0);
    if (!model_ || meshIndex_ < 0 ||
        meshIndex_ >= int(model_->meshes().size())) {
        header_->setText("No subobject selected");
        loading_ = false;
        return;
    }
    const auto& mesh = model_->meshes()[meshIndex_];
    QString mats;
    for (const auto& m : mesh.materialNames) {
        if (!mats.isEmpty()) mats += ", ";
        mats += QString::fromStdString(m);
    }
    header_->setText(QString("Subobject: %1    Materials: %2")
                         .arg(QString::fromStdString(mesh.name))
                         .arg(mats.isEmpty() ? "(none)" : mats));

    table_->setRowCount(int(mesh.textures.size()));
    for (int r = 0; r < int(mesh.textures.size()); ++r) {
        const auto& t = mesh.textures[r];
        auto* nameItem = new QTableWidgetItem(QString::fromStdString(t.name));

        QString usedIn;
        for (const auto& u : t.usages) {
            if (!usedIn.isEmpty()) usedIn += ", ";
            usedIn += QString("Pass %1 / Stage %2").arg(u.pass).arg(u.stage);
        }
        if (usedIn.isEmpty()) usedIn = "(not referenced by a pass)";
        auto* usedItem = new QTableWidgetItem(usedIn);
        usedItem->setFlags(usedItem->flags() & ~Qt::ItemIsEditable);

        std::string resolved =
            locator_ ? locator_->resolve(t.name) : std::string();
        auto* statusItem = new QTableWidgetItem(
            resolved.empty() ? "MISSING" : "found");
        statusItem->setFlags(statusItem->flags() & ~Qt::ItemIsEditable);
        auto* pathItem = new QTableWidgetItem(QString::fromStdString(resolved));
        pathItem->setFlags(pathItem->flags() & ~Qt::ItemIsEditable);
        if (resolved.empty())
            statusItem->setForeground(Qt::red);
        table_->setItem(r, 0, nameItem);
        table_->setItem(r, 1, usedItem);
        table_->setItem(r, 2, statusItem);
        table_->setItem(r, 3, pathItem);
    }
    table_->resizeColumnsToContents();
    loading_ = false;
}

void MaterialPanel::onItemChanged(int row, int col) {
    if (loading_ || col != 0 || !model_ || meshIndex_ < 0)
        return;
    const auto& mesh = model_->meshes()[meshIndex_];
    if (row >= int(mesh.textures.size()))
        return;
    QString oldName = QString::fromStdString(mesh.textures[row].name);
    QString newName = table_->item(row, 0)->text();
    if (newName == oldName || newName.isEmpty())
        return;
    emit textureRenamed(oldName, newName);
}

} // namespace gui
