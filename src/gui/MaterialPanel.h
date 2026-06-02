// MaterialPanel.h — right/bottom panel: editable table of the selected mesh's
// texture names (plus its material names, read-only). Editing a texture name
// emits textureRenamed(old, new). Also shows whether each texture resolved.
#pragma once

#include "TextureLocator.h"
#include "W3dModel.h"
#include <QWidget>

class QTableWidget;
class QLabel;

namespace gui {

class MaterialPanel : public QWidget {
    Q_OBJECT
public:
    explicit MaterialPanel(QWidget* parent = nullptr);
    void setContext(const w3d::W3dModel* model,
                    const w3d::TextureLocator* locator);
    void showMesh(int meshIndex);
    void refresh(); // re-read current mesh (after rename/options change)

signals:
    void textureRenamed(const QString& oldName, const QString& newName);

private slots:
    void onItemChanged(int row, int col);

private:
    const w3d::W3dModel* model_ = nullptr;
    const w3d::TextureLocator* locator_ = nullptr;
    int meshIndex_ = -1;
    bool loading_ = false;
    QTableWidget* table_ = nullptr;
    QLabel* header_ = nullptr;
};

} // namespace gui
