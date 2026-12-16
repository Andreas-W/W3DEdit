#include "MainWindow.h"

#include "BatchExportDialog.h"
#include "EditMeshTexturesDialog.h"
#include "GeometrySettingsDialog.h"
#include "MaterialListWidget.h"
#include "MaterialPanel.h"
#include "OptionsDialog.h"
#include "SubobjectTree.h"
#include "ViewportWidget.h"

#include <QCloseEvent>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QTabWidget>

namespace gui {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("W3DEdit");
    resize(1200, 800);

    viewport_ = new ViewportWidget(this);
    setCentralWidget(viewport_);

    // Left panel: toggle between the Subobjects tree and the Material list.
    tree_ = new SubobjectTree(this);
    matList_ = new MaterialListWidget(this);
    leftTabs_ = new QTabWidget(this);
    leftTabs_->addTab(tree_, "Subobjects");
    leftTabs_->addTab(matList_, "Materials");
    auto* leftDock = new QDockWidget("Browser", this);
    leftDock->setWidget(leftTabs_);
    addDockWidget(Qt::LeftDockWidgetArea, leftDock);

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

    auto* toolsMenu = menuBar()->addMenu("&Tools");
    toolsMenu->addAction("Edit Mesh/Textures…", this,
                         &MainWindow::onEditMeshTextures);
    toolsMenu->addAction("Geometry Settings…", this,
                         [this] { onGeometrySettings(-1); });
    toolsMenu->addAction("Batch Export…", this, &MainWindow::onBatchExport);

    connect(tree_, &SubobjectTree::meshSelected, materials_,
            &MaterialPanel::showMesh);
    connect(materials_, &MaterialPanel::textureRenamed, this,
            &MainWindow::onTextureRenamed);
    connect(matList_, &MaterialListWidget::objectActivated, this,
            &MainWindow::selectMeshByName);
    connect(matList_, &MaterialListWidget::textureRenamed, this,
            &MainWindow::onTextureRenamed);
    connect(tree_, &SubobjectTree::meshRenamed, this,
            &MainWindow::onMeshRenamed);
    connect(tree_, &SubobjectTree::boneRenamed, this,
            &MainWindow::onBoneRenamed);
    connect(tree_, &SubobjectTree::geometrySettingsRequested, this,
            &MainWindow::onGeometrySettings);

    // Restore most-recently-used folders.
    QSettings s("W3DEdit", "W3DEdit");
    lastOpenDir_ = s.value("lastOpenDir").toString();
    lastSaveDir_ = s.value("lastSaveDir").toString();

    applyTextureFolders();
    statusBar()->showMessage("Open a .W3D file to begin.");
}

void MainWindow::setDirty(bool dirty) {
    if (dirty_ == dirty)
        return;
    dirty_ = dirty;
    QString title = "W3DEdit";
    if (!currentPath_.isEmpty())
        title += " — " + QFileInfo(currentPath_).fileName();
    if (dirty_)
        title += " *";
    setWindowTitle(title);
}

bool MainWindow::confirmDiscardChanges() {
    if (!dirty_)
        return true;
    auto r = QMessageBox::warning(
        this, "Unsaved changes",
        "This model has unsaved changes. Save before continuing?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Cancel)
        return false;
    if (r == QMessageBox::Save) {
        onSaveAs();
        return !dirty_; // onSaveAs clears dirty_ on success
    }
    return true; // Discard
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (confirmDiscardChanges())
        event->accept();
    else
        event->ignore();
}

void MainWindow::selectMeshByName(const QString& meshName) {
    if (!model_)
        return;
    const auto& meshes = model_->meshes();
    for (int i = 0; i < int(meshes.size()); ++i) {
        if (QString::fromStdString(meshes[i].name) == meshName) {
            leftTabs_->setCurrentWidget(tree_);
            materials_->showMesh(i);
            break;
        }
    }
}

void MainWindow::applyTextureFolders() {
    QStringList folders = OptionsDialog::loadFolders();
    std::vector<std::string> v;
    for (const auto& f : folders)
        v.push_back(f.toStdString());
    locator_.setSearchFolders(v);
}

// Every rename rebuilds the model's typed views, which invalidates the Mesh /
// TextureRef pointers the widgets hold. Re-populate them all from the model.
void MainWindow::refreshViews() {
    tree_->populate(model_.get());
    matList_->populate(model_.get());
    materials_->refresh();
    viewport_->setModel(model_.get(), &locator_);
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
    matList_->populate(model_.get());
    materials_->setContext(model_.get(), &locator_);
    viewport_->setModel(model_.get(), &locator_);

    lastOpenDir_ = QFileInfo(path).absolutePath();
    QSettings("W3DEdit", "W3DEdit").setValue("lastOpenDir", lastOpenDir_);
    dirty_ = true; // force setDirty(false) to refresh the title
    setDirty(false);
    statusBar()->showMessage(
        QString("Loaded %1 — %2 meshes")
            .arg(QFileInfo(path).fileName())
            .arg(model_->meshes().size()));
}

void MainWindow::onOpen() {
    if (!confirmDiscardChanges())
        return;
    QString path = QFileDialog::getOpenFileName(this, "Open W3D model",
                                                lastOpenDir_,
                                                "W3D models (*.w3d *.W3D)");
    if (!path.isEmpty())
        openFile(path);
}

void MainWindow::onSaveAs() {
    if (!model_) {
        QMessageBox::information(this, "Save As", "No model loaded.");
        return;
    }
    QString path = QFileDialog::getSaveFileName(this, "Save W3D model as",
                                                lastSaveDir_,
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
            refreshViews();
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
    lastSaveDir_ = QFileInfo(path).absolutePath();
    QSettings("W3DEdit", "W3DEdit").setValue("lastSaveDir", lastSaveDir_);
    setDirty(false);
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

void MainWindow::onEditMeshTextures() {
    if (!model_) {
        QMessageBox::information(this, "Edit Mesh/Textures", "No model loaded.");
        return;
    }
    EditMeshTexturesDialog dlg(model_.get(), &locator_, this);
    // Live noise preview: rebuild the viewport whenever the model geometry changes.
    connect(&dlg, &EditMeshTexturesDialog::previewChanged, this,
            [this] { viewport_->setModel(model_.get(), &locator_); });
    int rc = dlg.exec();

    // Model may have changed (textures and/or noise) either way; refresh views.
    refreshViews();

    if (rc == QDialog::Accepted && (dlg.appliedCount() > 0 || model_->filtersActive())) {
        setDirty(true);
        statusBar()->showMessage(
            QString("Edit Mesh/Textures applied (textures: %1 chunk(s), filters: %2)")
                .arg(dlg.appliedCount())
                .arg(model_->filtersActive() ? "on" : "off"));
    }
}

void MainWindow::onBatchExport() {
    if (!model_) {
        QMessageBox::information(this, "Batch Export", "No model loaded.");
        return;
    }
    BatchExportDialog dlg(model_.get(), &locator_, this);
    dlg.exec();
}

void MainWindow::onGeometrySettings(int focusMesh) {
    if (!model_) {
        QMessageBox::information(this, "Geometry Settings", "No model loaded.");
        return;
    }
    if (model_->meshes().empty() && model_->boxes().empty()) {
        QMessageBox::information(this, "Geometry Settings",
                                 "This file has no meshes or collision boxes.");
        return;
    }
    GeometrySettingsDialog dlg(model_.get(), focusMesh, this);
    if (dlg.exec() != QDialog::Accepted || dlg.appliedCount() == 0)
        return;
    tree_->populate(model_.get()); // detail column shows the flags
    setDirty(true);
    statusBar()->showMessage(QString("Geometry settings: %1 field(s) changed")
                                 .arg(dlg.appliedCount()));
}

void MainWindow::onTextureRenamed(const QString& oldName,
                                  const QString& newName) {
    if (!model_)
        return;
    int n = model_->renameTexture(oldName.toStdString(), newName.toStdString());
    // Tree + viewport hold pointers into the (rebuilt) model; refresh them.
    refreshViews();
    if (n > 0)
        setDirty(true);
    statusBar()->showMessage(
        QString("Renamed texture in %1 chunk(s): %2 -> %3")
            .arg(n)
            .arg(oldName, newName));
}

void MainWindow::onMeshRenamed(int meshIndex, const QString& newName) {
    if (!model_ || meshIndex < 0 || meshIndex >= int(model_->meshes().size()))
        return;
    QString oldName = QString::fromStdString(model_->meshes()[meshIndex].name);
    std::string err;
    int n = model_->renameMesh(size_t(meshIndex), newName.toStdString(), &err);
    refreshViews();
    if (n == 0) {
        if (!err.empty())
            QMessageBox::warning(this, "Rename object",
                                 QString::fromStdString(err));
        return;
    }
    setDirty(true);
    materials_->showMesh(meshIndex); // index is stable across the rebuild
    statusBar()->showMessage(QString("Renamed object in %1 field(s): %2 -> %3")
                                 .arg(n)
                                 .arg(oldName, newName));
}

void MainWindow::onBoneRenamed(int pivotIndex, const QString& newName) {
    if (!model_)
        return;
    const auto& pivots = model_->hierarchy().pivots;
    if (pivotIndex < 0 || pivotIndex >= int(pivots.size()))
        return;
    QString oldName = QString::fromStdString(pivots[pivotIndex].name);
    std::string err;
    int n = model_->renameBone(size_t(pivotIndex), newName.toStdString(), &err);
    refreshViews();
    if (n == 0) {
        if (!err.empty())
            QMessageBox::warning(this, "Rename bone",
                                 QString::fromStdString(err));
        return;
    }
    setDirty(true);
    statusBar()->showMessage(
        QString("Renamed bone #%1: %2 -> %3").arg(pivotIndex).arg(oldName, newName));
}

} // namespace gui
