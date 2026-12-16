// MainWindow.h — ties the model, viewport, subobject tree and material panel
// together. Menu: Open, Save As, Options.
#pragma once

#include "TextureLocator.h"
#include "W3dModel.h"

#include <QMainWindow>
#include <memory>

class QTabWidget;

namespace gui {

class ViewportWidget;
class SubobjectTree;
class MaterialPanel;
class MaterialListWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    void openFile(const QString& path);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onOpen();
    void onSaveAs();
    void onOptions();
    void onEditMeshTextures();
    void onBatchExport();
    void onGeometrySettings(int focusMesh = -1);
    void onTextureRenamed(const QString& oldName, const QString& newName);
    void onMeshRenamed(int meshIndex, const QString& newName);
    void onBoneRenamed(int pivotIndex, const QString& newName);
    void selectMeshByName(const QString& meshName);

private:
    void applyTextureFolders();
    void refreshViews(); // re-populate every view from the (rebuilt) model
    void setDirty(bool dirty);
    bool confirmDiscardChanges(); // true => ok to proceed (saved/discarded)

    std::unique_ptr<w3d::W3dModel> model_;
    w3d::TextureLocator locator_;

    QTabWidget* leftTabs_ = nullptr;
    ViewportWidget* viewport_ = nullptr;
    SubobjectTree* tree_ = nullptr;
    MaterialListWidget* matList_ = nullptr;
    MaterialPanel* materials_ = nullptr;
    QString currentPath_;
    QString lastOpenDir_;
    QString lastSaveDir_;
    bool dirty_ = false;
};

} // namespace gui
