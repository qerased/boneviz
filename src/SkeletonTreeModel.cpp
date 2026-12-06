#include "SkeletonTreeModel.h"

#include <QString>
#include <QBrush>
#include <QFont>
#include "SkeletonColors.h"

SkeletonTreeModel::SkeletonTreeModel(QObject* parent)
    : QAbstractTableModel(parent)
{
}

void SkeletonTreeModel::setSkeleton(std::shared_ptr<Skeleton> skeleton)
{
    beginResetModel();
    m_skeleton = std::move(skeleton);
    endResetModel();
}

void SkeletonTreeModel::setLabeling(std::shared_ptr<const SkeletonLabeling> labeling)
{
    m_labeling = std::move(labeling);
    if (m_skeleton && !m_skeleton->joints.empty()) {
        emit dataChanged(index(0, 3),
                         index(static_cast<int>(m_skeleton->joints.size()) - 1, 3),
                         { Qt::DisplayRole, Qt::DecorationRole, Qt::ToolTipRole });
    }
}

void SkeletonTreeModel::setManualOverrides(const std::map<int, BoneCategory>& overrides)
{
    m_overrides = overrides;
    if (rowCount() > 0) emit dataChanged(index(0, 0), index(rowCount() - 1, 3), {Qt::FontRole, Qt::ToolTipRole});
}

void SkeletonTreeModel::refresh()
{
    beginResetModel();
    endResetModel();
}

int SkeletonTreeModel::jointIdAtRow(int row) const
{
    if (!m_skeleton || row < 0 || row >= static_cast<int>(m_skeleton->joints.size())) {
        return -1;
    }

    return m_skeleton->joints[static_cast<size_t>(row)].id;
}

int SkeletonTreeModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid() || !m_skeleton) {
        return 0;
    }

    return static_cast<int>(m_skeleton->joints.size());
}

int SkeletonTreeModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : 4;
}

QVariant SkeletonTreeModel::data(const QModelIndex& index, int role) const
{
    if (!m_skeleton || !index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }

    const auto& joint = m_skeleton->joints[static_cast<size_t>(index.row())];
    if (role == Qt::DecorationRole && index.column() == 3 && m_labeling)
        return SkeletonColors::categoryColor(m_labeling->categoryForJoint(joint.id));
    if (role == Qt::FontRole && m_overrides.count(joint.id)) {
        QFont font; font.setBold(true); return font;
    }
    if (role == Qt::ToolTipRole)
        return QStringLiteral("ID %1 • Parent %2\n%3")
            .arg(joint.id).arg(joint.parentId)
            .arg(m_overrides.count(joint.id) ? tr("Ручная правка") : tr("Предварительная автоматическая метка"));
    if (role != Qt::DisplayRole) return {};
    switch (index.column()) {
    case 0:
        return QString::fromStdString(joint.name);
    case 1:
        return joint.id;
    case 2:
        return joint.parentId;
    case 3:
        return m_labeling ? boneCategoryName(m_labeling->categoryForJoint(joint.id)) : QStringLiteral("Unknown");
    default:
        return {};
    }
}

QVariant SkeletonTreeModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }

    switch (section) {
    case 0:
        return tr("Сустав");
    case 1:
        return QStringLiteral("ID");
    case 2:
        return QStringLiteral("Parent");
    case 3:
        return tr("Категория");
    default:
        return {};
    }
}
