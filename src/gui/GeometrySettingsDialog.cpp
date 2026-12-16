#include "GeometrySettingsDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace gui {

using namespace w3d;

namespace {

enum Column {
    kColName = 0,
    kColType,
    kColFirstFlag, // flag columns: kColFirstFlag .. kColFirstFlag+kNumFlags-1
    kNumFlags = 10,
    kColSort = kColFirstFlag + kNumFlags,
    kColInfo,
    kNumCols
};

struct FlagDef {
    const char* title;
    uint32      bit;
    bool        collision; // collision bit (also valid for boxes)
    const char* tip;
};

// Same bit values for mesh and box collision types (w3d_file.h).
const FlagDef kFlags[kNumFlags] = {
    {"Hide", W3D_MESH_FLAG_HIDDEN, false,
     "Hidden by default (W3D_MESH_FLAG_HIDDEN). Max: Geometry Options > Hide."},
    {"2-Sided", W3D_MESH_FLAG_TWO_SIDED, false,
     "Render both faces (no back-face culling). Max: Geometry Options > 2-Sided."},
    {"Shadow", W3D_MESH_FLAG_CAST_SHADOW, false,
     "Mesh casts a shadow. Max: Geometry Options > Cast Shadow."},
    {"Shatter", W3D_MESH_FLAG_SHATTERABLE, false,
     "Shatterable (Renegade feature; ignored by the Generals engine). "
     "Max: Geometry Options > Shatterable."},
    {"NPatch", W3D_MESH_FLAG_NPATCHABLE, false,
     "Allow N-Patch tessellation. Max: Geometry Options > NPatchable."},
    {"Physical", W3D_MESH_FLAG_COLLISION_TYPE_PHYSICAL, true,
     "Physical collision. Max: Collision Options > Physical."},
    {"Projectile", W3D_MESH_FLAG_COLLISION_TYPE_PROJECTILE, true,
     "Projectiles (rays) collide with this. Max: Collision Options > Projectile."},
    {"Vis", W3D_MESH_FLAG_COLLISION_TYPE_VIS, true,
     "Vis rays collide with this. Max: Collision Options > Vis."},
    {"Camera", W3D_MESH_FLAG_COLLISION_TYPE_CAMERA, true,
     "Camera collides with this. Max: Collision Options > Camera."},
    {"Vehicle", W3D_MESH_FLAG_COLLISION_TYPE_VEHICLE, true,
     "Vehicles collide with this. Max: Collision Options > Vehicle."},
};

const FlagDef* flagForColumn(int col) {
    if (col < kColFirstFlag || col >= kColFirstFlag + kNumFlags)
        return nullptr;
    return &kFlags[col - kColFirstFlag];
}

constexpr uint32 kBoxKindMask = W3D_BOX_ATTRIBUTE_ORIENTED | W3D_BOX_ATTRIBUTE_ALIGNED;

// Geometry types the exporter writes without collision bits.
bool meshTypeHasNoCollision(uint32 attr) {
    uint32 geo = attr & W3D_MESH_FLAG_GEOMETRY_TYPE_MASK;
    return geo == W3D_MESH_FLAG_GEOMETRY_TYPE_SKIN ||
           geo == W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ALIGNED ||
           geo == W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ORIENTED;
}

QString fixedMeshTypeName(uint32 attr) {
    switch (attr & W3D_MESH_FLAG_GEOMETRY_TYPE_MASK) {
    case W3D_MESH_FLAG_GEOMETRY_TYPE_SKIN: return "Skin";
    case W3D_MESH_FLAG_GEOMETRY_TYPE_AABOX: return "AABox (legacy mesh)";
    case W3D_MESH_FLAG_GEOMETRY_TYPE_OBBOX: return "OBBox (legacy mesh)";
    case W3D_MESH_FLAG_GEOMETRY_TYPE_OBSOLETE_SHADOW: return "Shadow (obsolete)";
    default:
        return QString("Type 0x%1").arg(attr & W3D_MESH_FLAG_GEOMETRY_TYPE_MASK, 0, 16);
    }
}

QString prelitInfo(uint32 attr) {
    QStringList p;
    if (attr & W3D_MESH_FLAG_PRELIT_UNLIT) p << "unlit";
    if (attr & W3D_MESH_FLAG_PRELIT_VERTEX) p << "vertex";
    if (attr & W3D_MESH_FLAG_PRELIT_LIGHTMAP_MULTI_PASS) p << "lightmap multi-pass";
    if (attr & W3D_MESH_FLAG_PRELIT_LIGHTMAP_MULTI_TEXTURE) p << "lightmap multi-texture";
    return p.isEmpty() ? QString() : "prelit: " + p.join(", ");
}

} // namespace

GeometrySettingsDialog::GeometrySettingsDialog(W3dModel* model, int focusMesh,
                                               QWidget* parent)
    : QDialog(parent), model_(model) {
    setWindowTitle("Geometry Settings");
    resize(1100, 520);

    auto* layout = new QVBoxLayout(this);
    auto* intro = new QLabel(
        "W3D Export Settings stored in this file. Select several rows to change "
        "them together; click a flag's column header to toggle it on the "
        "selected rows (all rows if none are selected).",
        this);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    table_ = new QTableWidget(this);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->setVisible(false);
    layout->addWidget(table_, 1);

    auto* note = new QLabel(
        "<b>Not stored in the file</b> (used only while exporting, so not "
        "editable here): <i>Export Transform / Export Geometry</i> decide "
        "whether a bone or mesh exists at all; <i>Vertex Alpha</i> is baked "
        "into the vertex colour alpha; <i>Z Normals</i> is baked into the "
        "vertex normals; <i>Null</i>, <i>Dazzle</i> and <i>Aggregate</i> are "
        "separate chunk kinds. <i>Skin</i> and <i>Prelit</i> follow from the "
        "mesh data and are shown for reference only. <i>Sort</i> is the "
        "material's Static Sort Level (0 = none, max 32).",
        this);
    note->setWordWrap(true);
    layout->addWidget(note);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    buildTable();

    connect(table_, &QTableWidget::itemChanged, this,
            &GeometrySettingsDialog::onItemChanged);
    connect(table_->horizontalHeader(), &QHeaderView::sectionClicked, this,
            &GeometrySettingsDialog::onHeaderClicked);

    if (focusMesh >= 0 && focusMesh < int(model_->meshes().size()))
        table_->selectRow(focusMesh); // mesh rows come first, in mesh order
}

void GeometrySettingsDialog::buildTable() {
    updating_ = true;
    const auto& meshes = model_->meshes();
    const auto& boxes = model_->boxes();

    rows_.clear();
    for (int i = 0; i < int(meshes.size()); ++i)
        rows_.push_back({false, i, meshes[i].attributes, meshes[i].sortLevel});
    for (int i = 0; i < int(boxes.size()); ++i)
        rows_.push_back({true, i, boxes[i].attributes, 0});

    table_->setColumnCount(kNumCols);
    table_->setRowCount(int(rows_.size()));

    auto header = [&](int col, const QString& text, const QString& tip) {
        auto* h = new QTableWidgetItem(text);
        h->setToolTip(tip);
        table_->setHorizontalHeaderItem(col, h);
    };
    header(kColName, "Object", "Mesh or collision box name");
    header(kColType, "Type",
           "Geometry type. Meshes: Normal / Camera Aligned / Camera Oriented "
           "(skin and legacy types are fixed). Boxes: AABox / OBBox.");
    for (int f = 0; f < kNumFlags; ++f)
        header(kColFirstFlag + f, kFlags[f].title,
               QString(kFlags[f].tip) +
                   "\nClick the header to toggle it on the selected rows.");
    header(kColSort, "Sort",
           "MESH_HEADER3.SortLevel — the material's Static Sort Level in Max "
           "(0 = none, 1..32; higher draws later).");
    header(kColInfo, "Info", "Read-only details");

    for (int r = 0; r < int(rows_.size()); ++r) {
        const Row& row = rows_[r];

        auto* name = new QTableWidgetItem;
        auto* info = new QTableWidgetItem;
        if (row.isBox) {
            name->setText(QString::fromStdString(boxes[row.index].name));
            info->setText("collision box");
        } else {
            const Mesh& m = meshes[row.index];
            name->setText(QString::fromStdString(m.name));
            QStringList parts;
            parts << QString("%1 tris").arg(m.numTris);
            QString pre = prelitInfo(row.attr);
            if (!pre.isEmpty()) parts << pre;
            info->setText(parts.join(" · "));
        }
        name->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        info->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        table_->setItem(r, kColName, name);
        table_->setItem(r, kColInfo, info);

        // Type
        auto* combo = new QComboBox(table_);
        if (row.isBox) {
            combo->addItem("AABox", W3D_BOX_ATTRIBUTE_ALIGNED);
            combo->addItem("OBBox", W3D_BOX_ATTRIBUTE_ORIENTED);
            combo->setToolTip("AABox ignores the bone's rotation; OBBox rotates "
                              "with it. The stored extent was computed for the "
                              "exported type, so switching may change the box "
                              "if its bone is rotated.");
        } else if (W3dModel::meshGeometryTypeEditable(row.attr)) {
            combo->addItem("Normal", W3D_MESH_FLAG_GEOMETRY_TYPE_NORMAL);
            combo->addItem("Camera Aligned", W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ALIGNED);
            combo->addItem("Camera Oriented", W3D_MESH_FLAG_GEOMETRY_TYPE_CAMERA_ORIENTED);
        } else {
            combo->addItem(fixedMeshTypeName(row.attr),
                           row.attr & W3D_MESH_FLAG_GEOMETRY_TYPE_MASK);
            combo->setEnabled(false);
            combo->setToolTip("Fixed: describes how the mesh data is laid out.");
        }
        connect(combo, &QComboBox::activated, this, [this, r, combo](int idx) {
            setType(r, combo->itemData(idx).toUInt());
        });
        table_->setCellWidget(r, kColType, combo);

        // Flags
        for (int f = 0; f < kNumFlags; ++f) {
            auto* it = new QTableWidgetItem;
            table_->setItem(r, kColFirstFlag + f, it);
        }

        // Sort level
        if (row.isBox) {
            auto* blank = new QTableWidgetItem;
            blank->setFlags(Qt::ItemIsSelectable);
            table_->setItem(r, kColSort, blank);
        } else {
            auto* spin = new QSpinBox(table_);
            spin->setRange(0, W3D_MAX_SORT_LEVEL);
            spin->setSpecialValueText("none");
            connect(spin, &QSpinBox::valueChanged, this,
                    [this, r](int v) { if (!updating_) setSort(r, v); });
            table_->setCellWidget(r, kColSort, spin);
        }
        refreshRow(r);
    }

    table_->resizeColumnsToContents();
    table_->setColumnWidth(kColName, std::max(table_->columnWidth(kColName), 140));
    table_->horizontalHeader()->setStretchLastSection(true);
    updating_ = false;
}

bool GeometrySettingsDialog::flagApplicable(const Row& row, int col) const {
    const FlagDef* f = flagForColumn(col);
    if (!f)
        return false;
    if (row.isBox)
        return f->collision;
    // The exporter never sets collision bits on skin / camera-aligned /
    // camera-oriented meshes. Keep a bit that is already set clearable.
    if (f->collision && meshTypeHasNoCollision(row.attr))
        return (row.attr & f->bit) != 0;
    return true;
}

void GeometrySettingsDialog::refreshRow(int r) {
    const bool wasUpdating = updating_;
    updating_ = true;
    const Row& row = rows_[r];

    for (int f = 0; f < kNumFlags; ++f) {
        const int col = kColFirstFlag + f;
        QTableWidgetItem* it = table_->item(r, col);
        if (flagApplicable(row, col)) {
            it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                         Qt::ItemIsUserCheckable);
            it->setCheckState((row.attr & kFlags[f].bit) ? Qt::Checked
                                                         : Qt::Unchecked);
            it->setToolTip(kFlags[f].tip);
        } else {
            it->setFlags(Qt::ItemIsSelectable);
            it->setData(Qt::CheckStateRole, QVariant()); // no checkbox
            it->setToolTip(row.isBox
                               ? "Not stored for collision boxes."
                               : "The exporter writes no collision bits for "
                                 "this geometry type.");
        }
    }

    if (auto* combo = qobject_cast<QComboBox*>(table_->cellWidget(r, kColType))) {
        uint32 cur = row.isBox ? (row.attr & kBoxKindMask)
                               : (row.attr & W3D_MESH_FLAG_GEOMETRY_TYPE_MASK);
        int idx = combo->findData(cur);
        QSignalBlocker block(combo);
        if (idx >= 0)
            combo->setCurrentIndex(idx);
    }
    if (auto* spin = qobject_cast<QSpinBox*>(table_->cellWidget(r, kColSort))) {
        QSignalBlocker block(spin);
        spin->setValue(row.sort);
    }
    updating_ = wasUpdating;
}

std::vector<int> GeometrySettingsDialog::targetRows(int r) const {
    std::vector<int> out{r};
    const auto sel = table_->selectionModel()->selectedRows();
    bool rSelected = false;
    for (const auto& idx : sel)
        if (idx.row() == r) rSelected = true;
    if (!rSelected)
        return out;
    for (const auto& idx : sel)
        if (idx.row() != r)
            out.push_back(idx.row());
    return out;
}

void GeometrySettingsDialog::setFlag(int r, int col, bool on) {
    Row& row = rows_[r];
    if (!flagApplicable(row, col))
        return;
    const uint32 bit = flagForColumn(col)->bit;
    row.attr = on ? (row.attr | bit) : (row.attr & ~bit);
    refreshRow(r);
}

void GeometrySettingsDialog::setType(int r, uint32 type) {
    const bool srcBox = rows_[r].isBox;
    for (int t : targetRows(r)) {
        Row& row = rows_[t];
        if (row.isBox != srcBox)
            continue;
        if (row.isBox) {
            row.attr = (row.attr & ~kBoxKindMask) | type;
        } else {
            if (!W3dModel::meshGeometryTypeEditable(row.attr))
                continue;
            row.attr = (row.attr & ~W3D_MESH_FLAG_GEOMETRY_TYPE_MASK) | type;
            // Match the exporter: no collision on camera-facing meshes.
            if (meshTypeHasNoCollision(row.attr))
                row.attr &= ~W3D_MESH_FLAG_COLLISION_TYPE_MASK;
        }
        refreshRow(t);
    }
}

void GeometrySettingsDialog::setSort(int r, int sort) {
    for (int t : targetRows(r)) {
        if (rows_[t].isBox)
            continue;
        rows_[t].sort = sort;
        refreshRow(t);
    }
}

void GeometrySettingsDialog::onItemChanged(QTableWidgetItem* item) {
    if (updating_ || !item || !flagForColumn(item->column()))
        return;
    const int r = item->row(), col = item->column();
    if (!flagApplicable(rows_[r], col))
        return;
    const bool on = item->checkState() == Qt::Checked;
    for (int t : targetRows(r))
        setFlag(t, col, on);
}

void GeometrySettingsDialog::onHeaderClicked(int col) {
    if (!flagForColumn(col))
        return;
    std::vector<int> targets;
    for (const auto& idx : table_->selectionModel()->selectedRows())
        targets.push_back(idx.row());
    if (targets.empty())
        for (int r = 0; r < int(rows_.size()); ++r)
            targets.push_back(r);

    const uint32 bit = flagForColumn(col)->bit;
    bool anyOff = false;
    for (int r : targets)
        if (flagApplicable(rows_[r], col) && !(rows_[r].attr & bit))
            anyOff = true;
    for (int r : targets)
        setFlag(r, col, anyOff); // set all if any is off, else clear all
}

void GeometrySettingsDialog::accept() {
    QStringList errors;
    int changed = 0;
    for (const Row& row : rows_) {
        std::string err;
        if (row.isBox) {
            changed += model_->setBoxAttributes(size_t(row.index), row.attr, &err);
            if (!err.empty())
                errors << QString("%1: %2").arg(
                    QString::fromStdString(model_->boxes()[row.index].name),
                    QString::fromStdString(err));
            continue;
        }
        const QString name = QString::fromStdString(model_->meshes()[row.index].name);
        changed += model_->setMeshAttributes(size_t(row.index), row.attr, &err);
        if (!err.empty())
            errors << QString("%1: %2").arg(name, QString::fromStdString(err));
        changed += model_->setMeshSortLevel(size_t(row.index), row.sort, &err);
        if (!err.empty())
            errors << QString("%1: %2").arg(name, QString::fromStdString(err));
    }
    appliedCount_ = changed;
    if (!errors.isEmpty())
        QMessageBox::warning(this, "Geometry Settings",
                             "Some settings could not be applied:\n\n" +
                                 errors.join("\n"));
    QDialog::accept();
}

} // namespace gui
