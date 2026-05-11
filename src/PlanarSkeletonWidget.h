#pragma once

#include "Skeleton.h"
#include "labeling/SkeletonLabeling.h"

#include <QPointF>
#include <QWidget>

#include <memory>
#include <vector>

class PlanarSkeletonWidget : public QWidget {
    Q_OBJECT

public:
    explicit PlanarSkeletonWidget(QWidget* parent = nullptr);

    void setSkeleton(std::shared_ptr<Skeleton> skeleton);
    void setHighlightLeaves(bool enabled);
    void setSelectedJoint(int jointId);
    void setLabeling(std::shared_ptr<const SkeletonLabeling> labeling);
    void refreshLayout();

signals:
    void jointSelected(int jointId);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    int leafWeight(int jointId, std::vector<int>& memo) const;
    void layoutJoint(int jointId, const QPointF& position, double angleStart, double angleEnd, double incomingAngle);
    float edgeLength(int parentId, int childId) const;
    QRectF layoutBounds() const;
    QPointF toScreen(const QPointF& point, const QRectF& bounds, double scale) const;
    int jointAt(const QPointF& screenPosition) const;
    void rebuildLayout();

    std::shared_ptr<Skeleton> m_skeleton;
    std::vector<QPointF> m_positions;
    std::vector<bool> m_hasPosition;
    bool m_highlightLeaves = false;
    int m_selectedJointId = -1;
    std::shared_ptr<const SkeletonLabeling> m_labeling;
};
