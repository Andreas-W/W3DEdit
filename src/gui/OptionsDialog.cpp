#include "OptionsDialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace gui {

namespace {
QSettings settings() { return QSettings("W3DEdit", "W3DEdit"); }
} // namespace

QStringList OptionsDialog::loadFolders() {
    return settings().value("textureFolders").toStringList();
}

void OptionsDialog::saveFolders(const QStringList& folders) {
    QSettings s("W3DEdit", "W3DEdit");
    s.setValue("textureFolders", folders);
}

OptionsDialog::OptionsDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("Options — Texture Search Folders");
    resize(560, 360);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(
        "Textures are searched in the model's own folder first, then these "
        "folders in order:",
        this));

    auto* row = new QHBoxLayout();
    list_ = new QListWidget(this);
    list_->addItems(loadFolders());
    row->addWidget(list_);

    auto* btns = new QVBoxLayout();
    auto* add = new QPushButton("Add…", this);
    auto* rem = new QPushButton("Remove", this);
    auto* up = new QPushButton("Up", this);
    auto* down = new QPushButton("Down", this);
    btns->addWidget(add);
    btns->addWidget(rem);
    btns->addWidget(up);
    btns->addWidget(down);
    btns->addStretch();
    row->addLayout(btns);
    layout->addLayout(row);

    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok |
                                         QDialogButtonBox::Cancel,
                                     this);
    layout->addWidget(box);

    connect(add, &QPushButton::clicked, this, &OptionsDialog::addFolder);
    connect(rem, &QPushButton::clicked, this, &OptionsDialog::removeFolder);
    connect(up, &QPushButton::clicked, this, &OptionsDialog::moveUp);
    connect(down, &QPushButton::clicked, this, &OptionsDialog::moveDown);
    connect(box, &QDialogButtonBox::accepted, this, &OptionsDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &OptionsDialog::reject);
}

void OptionsDialog::addFolder() {
    QString dir = QFileDialog::getExistingDirectory(this, "Add texture folder");
    if (!dir.isEmpty())
        list_->addItem(dir);
}

void OptionsDialog::removeFolder() {
    delete list_->takeItem(list_->currentRow());
}

void OptionsDialog::moveUp() {
    int r = list_->currentRow();
    if (r > 0) {
        auto* it = list_->takeItem(r);
        list_->insertItem(r - 1, it);
        list_->setCurrentRow(r - 1);
    }
}

void OptionsDialog::moveDown() {
    int r = list_->currentRow();
    if (r >= 0 && r < list_->count() - 1) {
        auto* it = list_->takeItem(r);
        list_->insertItem(r + 1, it);
        list_->setCurrentRow(r + 1);
    }
}

void OptionsDialog::accept() {
    QStringList folders;
    for (int i = 0; i < list_->count(); ++i)
        folders << list_->item(i)->text();
    saveFolders(folders);
    QDialog::accept();
}

} // namespace gui
