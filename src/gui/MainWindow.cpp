#include "MainWindow.h"

#include "MaterialPanel.h"
#include "OptionsDialog.h"
#include "SubobjectTree.h"
#include "ViewportWidget.h"

#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>

namespace gui {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("W3DEdit");
    resize(1200, 800);

    viewport_ = new ViewportWidget(this);
    setCentralWidget(viewport_);

    tree_ = new SubobjectTree(this);
    auto* treeDock = new QDockWidget("Subobjects", this);
    treeDock->setWidget(tree_);
    addDockWidget(Qt::LeftDockWidgetArea, treeDock);

    materials_ = new MaterialPanel(this);
    auto* matDock = new QDockWidget("Materials & Textures", this);
    matDock->setWidget(materials_);
    addDockWidget(Qt::BottomDockWidgetArea, matDock);

    auto* fileMenu = menuBar()->addMenu("&File");
    fileMenu->addAction("&Open…", QKeySequence::Open, this, &MainWindow::onOpen);
    fileMenu->addAction("Save &As…", QKeySequence::SaveAs, this,
                        &MainWindow::onSaveAs);
    fileMenu->addSeparator();
    fileMenu->addAction("&Options…", this, &MainWindow::onOptions);
    fileMenu->addSeparator();
    fileMenu->addAction("E&xit", this, &QWidget::close);

    connect(tree_, &SubobjectTree::meshSelected, materials_,
            &MaterialPanel::showMesh);
    connect(materials_, &MaterialPanel::textureRenamed, this,
            &MainWindow::onTextureRenamed);

    applyTextureFolders();
    statusBar()->showMessage("Open a .W3D file to begin.");
}

void MainWindow::applyTextureFolders() {
    QStringList folders = OptionsDialog::loadFolders();
    std::vector<std::string> v;
    for (const auto& f : folders)
        v.push_back(f.toStdString());
    locator_.setSearchFolders(v);
}

void MainWindow::openFile(const QString& path) {
    auto model = std::make_unique<w3d::W3dModel>();
    std::string err;
    if (!model->load(path.toStdString(), &err)) {
        QMessageBox::critical(this, "Open failed",
                              QString::fromStdString(err));
        return;
    }
    model_ = std::move(model);
    currentPath_ = path;
    locator_.setModelDir(QFileInfo(path).absolutePath().toStdString());

    tree_->populate(model_.get());
    materials_->setContext(model_.get(), &locator_);
    viewport_->setModel(model_.get(), &locator_);
    setWindowTitle("W3DEdit — " + QFileInfo(path).fileName());
    statusBar()->showMessage(
        QString("Loaded %1 — %2 meshes")
            .arg(QFileInfo(path).fileName())
            .arg(model_->meshes().size()));
}

void MainWindow::onOpen() {
    QString path = QFileDialog::getOpenFileName(this, "Open W3D model", {},
                                                "W3D models (*.w3d *.W3D)");
    if (!path.isEmpty())
        openFile(path);
}

void MainWindow::onSaveAs() {
    if (!model_) {
        QMessageBox::information(this, "Save As", "No model loaded.");
        return;
    }
    QString path = QFileDialog::getSaveFileName(this, "Save W3D model as", {},
                                                "W3D models (*.w3d *.W3D)");
    if (path.isEmpty())
        return;

    // W3D name fields are char[16] => max 15 characters. The internal model
    // name must equal the filename stem for the game/W3DView to resolve the
    // model; a longer stem would be truncated, breaking that match and leaving
    // the model blank. Block it and make the user choose a shorter name.
    QString stem = QFileInfo(path).completeBaseName();
    while (stem.length() > 15) {
        QString suggested = stem.left(15);
        QMessageBox box(this);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle("Filename too long for W3D");
        box.setText(QString("W3D model names are limited to 15 characters, but "
                            "\"%1\" has %2.\n\nThe internal model name must match "
                            "the filename or the model will not load (it shows up "
                            "blank). Please choose a name of 15 characters or "
                            "fewer.")
                        .arg(stem).arg(stem.length()));
        auto* rename = box.addButton("Choose shorter name…", QMessageBox::AcceptRole);
        box.addButton("Cancel", QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() != rename)
            return; // cancelled
        QString dir = QFileInfo(path).absolutePath();
        path = QFileDialog::getSaveFileName(
            this, "Save W3D model as (max 15 chars)",
            dir + "/" + suggested + ".w3d", "W3D models (*.w3d *.W3D)");
        if (path.isEmpty())
            return;
        stem = QFileInfo(path).completeBaseName();
    }

    // Auto-rename the embedded internal model name to match the new filename
    // stem (W3D convention is uppercase). Generals identifies models by this
    // internal name, so the filename and internal name must agree.
    QString newBase = QFileInfo(path).completeBaseName().toUpper();
    QString oldBase = QString::fromStdString(model_->modelName());
    QString renameMsg;
    if (!newBase.isEmpty() && newBase != oldBase) {
        std::string rerr;
        int n = model_->renameModel(newBase.toStdString(), &rerr);
        if (n > 0) {
            renameMsg = QString("  (renamed internal name %1 -> %2 in %3 fields)")
                            .arg(oldBase, newBase)
                            .arg(n);
            // typed views were rebuilt; refresh dependent UI
            tree_->populate(model_.get());
            materials_->refresh();
            viewport_->setModel(model_.get(), &locator_);
        }
        if (!rerr.empty())
            QMessageBox::warning(this, "Rename note",
                                 QString::fromStdString(rerr));
    }

    std::string err;
    if (!model_->saveAs(path.toStdString(), &err)) {
        QMessageBox::critical(this, "Save failed", QString::fromStdString(err));
        return;
    }
    currentPath_ = path;
    setWindowTitle("W3DEdit — " + QFileInfo(path).fileName());
    statusBar()->showMessage("Saved " + path + renameMsg);
}

void MainWindow::onOptions() {
    OptionsDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        applyTextureFolders();
        materials_->refresh();
        viewport_->reloadTextures();
    }
}

void MainWindow::onTextureRenamed(const QString& oldName,
                                  const QString& newName) {
    if (!model_)
        return;
    int n = model_->renameTexture(oldName.toStdString(), newName.toStdString());
    // Tree + viewport hold pointers into the (rebuilt) model; refresh them.
    tree_->populate(model_.get());
    materials_->refresh();
    viewport_->setModel(model_.get(), &locator_);
    statusBar()->showMessage(
        QString("Renamed texture in %1 chunk(s): %2 -> %3")
            .arg(n)
            .arg(oldName, newName));
}

} // namespace gui
