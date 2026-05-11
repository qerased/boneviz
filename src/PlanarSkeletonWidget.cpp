#include "PlanarSkeletonWidget.h"

#include "SkeletonColors.h"

#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr double pi = 3.14159265358979323846;
constexpr double margin = 32.0;
constexpr double nodeRadius = 5.0;

QPointF pointFromAngle(const QPointF& origin, double angle, double length)
{
    return origin + QPointF(std::cos(angle) * length, std::sin(angle) * length);
}
}

PlanarSkeletonWidget::PlanarSkeletonWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(520, 420);
    setMouseTracking(true);
    setWindowTitle(QStringLiteral("Planar Skeleton"));
}

void PlanarSkeletonWidget::setSkeleton(std::shared_ptr<Skeleton> skeleton)
{
    m_skeleton = std::move(skeleton);
    rebuildLayout();
    update();
}

void PlanarSkeletonWidget::setHighlightLeaves(bool enabled)
{
    m_highlightLeaves = enabled;
    update();
}

void PlanarSkeletonWidget::setSelectedJoint(int jointId)
{
    m_selectedJointId = jointId;
    update();
}

void PlanarSkeletonWidget::setLabeling(std::shared_ptr<const SkeletonLabeling> labeling)
{
    m_labeling = std::move(labeling);
    update();
}

void PlanarSkeletonWidget::refreshLayout()
{
    rebuildLayout();
    update();
}

void PlanarSkeletonWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), SkeletonColors::backgroundColor());

    if (!m_skeleton || m_skeleton->empty() || m_positions.empty()) {
        painter.setPen(QColor(150, 158, 166));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("No skeleton loaded"));
        return;
    }

    const QRectF bounds = layoutBounds();
    const double availableWidth = std::max(1.0, static_cast<double>(width()) - margin * 2.0);
    const double availableHeight = std::max(1.0, static_cast<double>(height()) - margin * 2.0);
    const double scale = std::min(availableWidth / std::max(bounds.width(), 0.001),
                                  availableHeight / std::max(bounds.height(), 0.001));
    const SkeletonColorState colorState { m_highlightLeaves, m_selectedJointId, m_labeling };

    painter.setPen(QPen(QColor(120, 128, 136), 2.0));
    for (const auto& joint : m_skeleton->joints) {
        if (joint.parentId < 0 || joint.parentId >= static_cast<int>(m_skeleton->joints.size())) {
            continue;
        }
        if (!m_hasPosition[static_cast<size_t>(joint.id)] ||
            !m_hasPosition[static_cast<size_t>(joint.parentId)]) {
            continue;
        }

        painter.setPen(QPen(SkeletonColors::edgeColor(joint, colorState), 2.0));
        painter.drawLine(toScreen(m_positions[static_cast<size_t>(joint.parentId)], bounds, scale),
                         toScreen(m_positions[static_cast<size_t>(joint.id)], bounds, scale));
    }

    for (const auto& joint : m_skeleton->joints) {
        if (!m_hasPosition[static_cast<size_t>(joint.id)]) {
            continue;
        }

        const QPointF center = toScreen(m_positions[static_cast<size_t>(joint.id)], bounds, scale);
        const bool selected = joint.id == m_selectedJointId;
        painter.setPen(selected ? QPen(QColor(255, 255, 255), 2.0) : Qt::NoPen);
        painter.setBrush(SkeletonColors::jointColor(joint, colorState));
        painter.drawEllipse(center, selected ? nodeRadius + 2.0 : nodeRadius, selected ? nodeRadius + 2.0 : nodeRadius);
    }
}

void PlanarSkeletonWidget::mousePressEvent(QMouseEvent* event)
{
    const int jointId = jointAt(event->position());
    if (jointId >= 0) {
        emit jointSelected(jointId);
    }
}

int PlanarSkeletonWidget::leafWeight(int jointId, std::vector<int>& memo) const
{
    if (!m_skeleton || jointId < 0 || jointId >= static_cast<int>(m_skeleton->joints.size())) {
        return 0;
    }
    if (memo[static_cast<size_t>(jointId)] >= 0) {
        return memo[static_cast<size_t>(jointId)];
    }

    const auto& children = m_skeleton->joints[static_cast<size_t>(jointId)].children;
    if (children.empty()) {
        memo[static_cast<size_t>(jointId)] = 1;
        return 1;
    }

    int total = 0;
    for (const int childId : children) {
        total += leafWeight(childId, memo);
    }
    memo[static_cast<size_t>(jointId)] = std::max(total, 1);
    return memo[static_cast<size_t>(jointId)];
}

void PlanarSkeletonWidget::layoutJoint(int jointId,
                                       const QPointF& position,
                                       double angleStart,
                                       double angleEnd,
                                       double incomingAngle)
{
    if (!m_skeleton || jointId < 0 || jointId >= static_cast<int>(m_skeleton->joints.size())) {
        return;
    }

    m_positions[static_cast<size_t>(jointId)] = position;
    m_hasPosition[static_cast<size_t>(jointId)] = true;

    const auto& children = m_skeleton->joints[static_cast<size_t>(jointId)].children;
    if (children.empty()) {
        return;
    }

    std::vector<int> memo(m_skeleton->joints.size(), -1);
    int totalWeight = 0;
    for (const int childId : children) {
        totalWeight += leafWeight(childId, memo);
    }

    double cursor = angleStart;
    for (const int childId : children) {
        const double span = (angleEnd - angleStart) * static_cast<double>(leafWeight(childId, memo)) /
            static_cast<double>(std::max(totalWeight, 1));
        const double childStart = cursor;
        const double childEnd = cursor + span;
        double childAngle = (childStart + childEnd) * 0.5;
        if (children.size() == 1) {
            childAngle = incomingAngle;
        }

        const QPointF childPosition = pointFromAngle(position, childAngle, edgeLength(jointId, childId));
        layoutJoint(childId, childPosition, childStart, childEnd, childAngle);
        cursor = childEnd;
    }
}

float PlanarSkeletonWidget::edgeLength(int parentId, int childId) const
{
    if (!m_skeleton ||
        parentId < 0 || parentId >= static_cast<int>(m_skeleton->joints.size()) ||
        childId < 0 || childId >= static_cast<int>(m_skeleton->joints.size())) {
        return 1.0f;
    }

    const auto& parent = m_skeleton->joints[static_cast<size_t>(parentId)];
    const auto& child = m_skeleton->joints[static_cast<size_t>(childId)];
    const float length = (child.globalPosition - parent.globalPosition).length();
    return std::max(length, 0.001f);
}

QRectF PlanarSkeletonWidget::layoutBounds() const
{
    QPointF minPoint(std::numeric_limits<double>::max(), std::numeric_limits<double>::max());
    QPointF maxPoint(std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest());

    for (size_t i = 0; i < m_positions.size(); ++i) {
        if (!m_hasPosition[i]) {
            continue;
        }
        const QPointF& point = m_positions[i];
        minPoint.setX(std::min(minPoint.x(), point.x()));
        minPoint.setY(std::min(minPoint.y(), point.y()));
        maxPoint.setX(std::max(maxPoint.x(), point.x()));
        maxPoint.setY(std::max(maxPoint.y(), point.y()));
    }

    QRectF bounds(minPoint, maxPoint);
    if (bounds.width() < 0.001) {
        bounds.adjust(-0.5, 0.0, 0.5, 0.0);
    }
    if (bounds.height() < 0.001) {
        bounds.adjust(0.0, -0.5, 0.0, 0.5);
    }
    return bounds;
}

QPointF PlanarSkeletonWidget::toScreen(const QPointF& point, const QRectF& bounds, double scale) const
{
    const QPointF centered = point - bounds.center();
    return QPointF(width() * 0.5 + centered.x() * scale,
                   height() * 0.5 + centered.y() * scale);
}

int PlanarSkeletonWidget::jointAt(const QPointF& screenPosition) const
{
    if (!m_skeleton || m_skeleton->empty() || m_positions.empty()) {
        return -1;
    }

    const QRectF bounds = layoutBounds();
    const double availableWidth = std::max(1.0, static_cast<double>(width()) - margin * 2.0);
    const double availableHeight = std::max(1.0, static_cast<double>(height()) - margin * 2.0);
    const double scale = std::min(availableWidth / std::max(bounds.width(), 0.001),
                                  availableHeight / std::max(bounds.height(), 0.001));

    int nearestJointId = -1;
    double nearestDistance = std::numeric_limits<double>::max();
    for (const auto& joint : m_skeleton->joints) {
        if (!m_hasPosition[static_cast<size_t>(joint.id)]) {
            continue;
        }

        const QPointF point = toScreen(m_positions[static_cast<size_t>(joint.id)], bounds, scale);
        const double distance = std::hypot(point.x() - screenPosition.x(), point.y() - screenPosition.y());
        if (distance < nearestDistance) {
            nearestDistance = distance;
            nearestJointId = joint.id;
        }
    }

    return nearestDistance <= nodeRadius * 2.2 ? nearestJointId : -1;
}

void PlanarSkeletonWidget::rebuildLayout()
{
    m_positions.clear();
    m_hasPosition.clear();

    if (!m_skeleton || m_skeleton->empty()) {
        return;
    }

    m_skeleton->computeChildren();
    m_positions.resize(m_skeleton->joints.size());
    m_hasPosition.assign(m_skeleton->joints.size(), false);

    std::vector<int> roots;
    for (const auto& joint : m_skeleton->joints) {
        if (joint.parentId < 0 || joint.parentId >= static_cast<int>(m_skeleton->joints.size())) {
            roots.push_back(joint.id);
        }
    }

    if (roots.empty()) {
        roots.push_back(0);
    }

    if (roots.size() == 1) {
        layoutJoint(roots.front(), QPointF(0.0, 0.0), -pi, pi, -pi * 0.5);
        return;
    }

    const double rootSpacing = std::max(static_cast<double>(m_skeleton->radius()) * 2.0, 1.0);
    const double startX = -rootSpacing * static_cast<double>(roots.size() - 1) * 0.5;
    for (size_t i = 0; i < roots.size(); ++i) {
        layoutJoint(roots[i], QPointF(startX + rootSpacing * static_cast<double>(i), 0.0), -pi, pi, -pi * 0.5);
    }
}
