// MainWindow.h — ties the model, viewport, subobject tree and material panel
// together. Menu: Open, Save As, Options.
#pragma once

#include "TextureLocator.h"
#include "W3dModel.h"

#include <QMainWindow>
#include <memory>

namespace gui {

class ViewportWidget;
class SubobjectTree;
class MaterialPanel;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    void openFile(const QString& path);

private slots:
    void onOpen();
    void onSaveAs();
    void onOptions();
    void onTextureRenamed(const QString& oldName, const QString& newName);

private:
    void applyTextureFolders();

    std::unique_ptr<w3d::W3dModel> model_;
    w3d::TextureLocator locator_;

    ViewportWidget* viewport_ = nullptr;
    SubobjectTree* tree_ = nullptr;
    MaterialPanel* materials_ = nullptr;
    QString currentPath_;
};

} // namespace gui
