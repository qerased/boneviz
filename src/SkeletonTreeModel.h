#pragma once

#include "Skeleton.h"
#include "labeling/SkeletonLabeling.h"

#include <QAbstractTableModel>

#include <memory>
#include <map>

class SkeletonTreeModel : public QAbstractTableModel {
    Q_OBJECT

public:
    explicit SkeletonTreeModel(QObject* parent = nullptr);

    void setSkeleton(std::shared_ptr<Skeleton> skeleton);
    void setLabeling(std::shared_ptr<const SkeletonLabeling> labeling);
    void refresh();
    void setManualOverrides(const std::map<int, BoneCategory>& overrides);
    int jointIdAtRow(int row) const;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    std::map<int, BoneCategory> m_overrides;
    std::shared_ptr<Skeleton> m_skeleton;
    std::shared_ptr<const SkeletonLabeling> m_labeling;
};
