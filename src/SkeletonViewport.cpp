#include "SkeletonViewport.h"

#include <QMouseEvent>
#include <QOpenGLFunctions>
#include <QWheelEvent>

#if defined(Q_OS_MACOS)
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif

#include <algorithm>
#include <cmath>

SkeletonViewport::SkeletonViewport(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(640, 480);
}

void SkeletonViewport::setSkeleton(std::shared_ptr<Skeleton> skeleton)
{
    m_skeleton = std::move(skeleton);
    resetCamera();
    update();
}

void SkeletonViewport::setHighlightLeaves(bool enabled)
{
    m_highlightLeaves = enabled;
    update();
}

void SkeletonViewport::setShowAxes(bool enabled)
{
    m_showAxes = enabled;
    update();
}

void SkeletonViewport::setSelectedJoint(int jointId)
{
    m_selectedJointId = jointId;
    update();
}

void SkeletonViewport::setLabeling(std::shared_ptr<const SkeletonLabeling> labeling)
{
    m_labeling = std::move(labeling);
    update();
}

void SkeletonViewport::setChainHighlights(std::vector<int> chainIdByChildJoint, std::vector<int> selectedChainJointIds, int selectedChainId)
{
    m_chainIdByChildJoint = std::move(chainIdByChildJoint);
    m_selectedChainJointIds = std::move(selectedChainJointIds);
    m_selectedChainId = selectedChainId;
    update();
}

void SkeletonViewport::setCenterJoint(int jointId)
{
    if (!m_skeleton || jointId < 0 || jointId >= static_cast<int>(m_skeleton->joints.size())) {
        return;
    }

    m_centerJointId = jointId;
    resetCamera();
}

void SkeletonViewport::clearCenterJoint()
{
    m_centerJointId = -1;
    resetCamera();
}

void SkeletonViewport::resetCamera()
{
    m_target = m_skeleton && !m_skeleton->empty() ? centeredSkeletonCenter() : QVector3D();
    m_pan = {};
    m_distance = 1.0f;
    m_yaw = 35.0f;
    m_pitch = -20.0f;
    m_sceneRadius = 1.0f;
    if (m_skeleton && !m_skeleton->empty()) {
        // Fit rendered positions, without the analysis radius's unit-sized floor.
        float radius = 0.0f;
        for (const auto& joint : m_skeleton->joints)
            radius = std::max(radius, (joint.globalPosition - originOffset() - m_target).length());
        if (std::isfinite(radius) && radius > 0.0f) m_sceneRadius = radius;

        const QVector3D backward = (cameraPosition() - m_target).normalized();
        const QVector3D right = QVector3D::crossProduct(-backward, QVector3D(0, 1, 0)).normalized();
        const QVector3D up = QVector3D::crossProduct(right, -backward).normalized();
        float minX = 0, maxX = 0, minY = 0, maxY = 0;
        bool first = true;
        for (const auto& joint : m_skeleton->joints) {
            const QVector3D p = joint.globalPosition - originOffset() - m_target;
            const float x = QVector3D::dotProduct(p, right), y = QVector3D::dotProduct(p, up);
            if (first) { minX = maxX = x; minY = maxY = y; first = false; }
            minX = std::min(minX, x); maxX = std::max(maxX, x);
            minY = std::min(minY, y); maxY = std::max(maxY, y);
        }
        m_target += right * ((minX + maxX) * 0.5f) + up * ((minY + maxY) * 0.5f);
        constexpr float tanHalfVerticalFov = 0.41421356f; // 45 degrees
        const float aspect = static_cast<float>(std::max(width(), 1)) / std::max(height(), 1);
        m_distance = m_sceneRadius * 0.05f;
        for (const auto& joint : m_skeleton->joints) {
            const QVector3D p = joint.globalPosition - originOffset() - m_target;
            const float extent = std::max(std::abs(QVector3D::dotProduct(p, right)) / (tanHalfVerticalFov * aspect),
                                          std::abs(QVector3D::dotProduct(p, up)) / tanHalfVerticalFov);
            m_distance = std::max(m_distance, QVector3D::dotProduct(p, backward) +
                                 std::max(extent * 1.15f, m_sceneRadius * 0.05f));
        }
    }
    update();
}

void SkeletonViewport::initializeGL()
{
    glClearColor(0.07f, 0.08f, 0.09f, 1.0f);
    glEnable(GL_DEPTH_TEST);
}

void SkeletonViewport::resizeGL(int width, int height)
{
    glViewport(0, 0, width, height);
}

void SkeletonViewport::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (!m_skeleton || m_skeleton->empty()) {
        return;
    }

    m_renderer.render(context()->functions(),
                      *m_skeleton,
                      projectionMatrix(),
                      viewMatrix(),
                      m_highlightLeaves,
                      m_selectedJointId,
                      m_labeling,
                      m_chainIdByChildJoint,
                      m_selectedChainJointIds,
                      m_selectedChainId,
                      m_showAxes,
                      originOffset());
}

void SkeletonViewport::mousePressEvent(QMouseEvent* event)
{
    m_lastMousePos = event->pos();
}

void SkeletonViewport::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint delta = event->pos() - m_lastMousePos;
    m_lastMousePos = event->pos();

    if (event->buttons() & Qt::LeftButton) {
        m_yaw += static_cast<float>(delta.x()) * -0.35f;
        m_pitch = std::clamp(m_pitch + static_cast<float>(delta.y()) * 0.35f, -89.0f, 89.0f);
        update();
    } else if (event->buttons() & (Qt::RightButton | Qt::MiddleButton)) {
        const float panScale = m_distance * 0.0018f;
        const QVector3D eye = cameraPosition();
        const QVector3D forward = (m_target + m_pan - eye).normalized();
        const QVector3D right = QVector3D::crossProduct(forward, QVector3D(0.0f, 1.0f, 0.0f)).normalized();
        const QVector3D up = QVector3D::crossProduct(right, forward).normalized();
        m_pan += (-right * static_cast<float>(delta.x()) + up * static_cast<float>(delta.y())) * panScale;
        update();
    }
}

void SkeletonViewport::wheelEvent(QWheelEvent* event)
{
    const float steps = static_cast<float>(event->angleDelta().y()) / 120.0f;
    m_distance *= std::pow(0.85f, steps);
    m_distance = std::clamp(m_distance, m_sceneRadius * 0.02f, m_sceneRadius * 1000.0f);
    update();
}

QMatrix4x4 SkeletonViewport::viewMatrix() const
{
    QMatrix4x4 view;
    view.lookAt(cameraPosition(), m_target + m_pan, QVector3D(0.0f, 1.0f, 0.0f));
    return view;
}

QMatrix4x4 SkeletonViewport::projectionMatrix() const
{
    QMatrix4x4 projection;
    const float aspect = height() > 0 ? static_cast<float>(width()) / static_cast<float>(height()) : 1.0f;
    // Re-evaluate depth bounds while playing, but keep the user's camera fixed.
    const QVector3D eye = cameraPosition();
    const QVector3D forward = (m_target + m_pan - eye).normalized();
    float farDepth = m_distance + m_sceneRadius;
    if (m_skeleton) {
        for (const auto& joint : m_skeleton->joints)
            farDepth = std::max(farDepth, QVector3D::dotProduct(joint.globalPosition - originOffset() - eye, forward) + m_sceneRadius);
    }
    projection.perspective(45.0f, aspect, m_sceneRadius * 0.001f, farDepth);
    return projection;
}

QVector3D SkeletonViewport::cameraPosition() const
{
    constexpr float pi = 3.14159265358979323846f;
    const float yaw = m_yaw * pi / 180.0f;
    const float pitch = m_pitch * pi / 180.0f;

    const QVector3D direction(std::cos(pitch) * std::sin(yaw),
                              std::sin(pitch),
                              std::cos(pitch) * std::cos(yaw));
    return m_target + m_pan + direction * m_distance;
}

QVector3D SkeletonViewport::originOffset() const
{
    if (!m_skeleton || m_centerJointId < 0 || m_centerJointId >= static_cast<int>(m_skeleton->joints.size())) {
        return {};
    }

    return m_skeleton->joints[static_cast<size_t>(m_centerJointId)].globalPosition;
}

QVector3D SkeletonViewport::centeredSkeletonCenter() const
{
    if (!m_skeleton || m_skeleton->empty()) {
        return {};
    }

    return m_skeleton->center() - originOffset();
}
