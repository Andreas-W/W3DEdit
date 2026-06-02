// OptionsDialog.h — manage the ordered list of texture search folders.
// Persisted in QSettings under "textureFolders".
#pragma once

#include <QDialog>
#include <QStringList>

class QListWidget;

namespace gui {

class OptionsDialog : public QDialog {
    Q_OBJECT
public:
    explicit OptionsDialog(QWidget* parent = nullptr);

    static QStringList loadFolders();
    static void saveFolders(const QStringList& folders);

private slots:
    void addFolder();
    void removeFolder();
    void moveUp();
    void moveDown();
    void accept() override;

private:
    QListWidget* list_ = nullptr;
};

} // namespace gui
