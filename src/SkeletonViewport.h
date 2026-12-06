#pragma once

#include "labeling/SkeletonLabeling.h"
#include "SkeletonRenderer.h"

#include <QOpenGLWidget>
#include <QVector3D>

#include <memory>
#include <vector>

class SkeletonViewport : public QOpenGLWidget {
    Q_OBJECT

public:
    explicit SkeletonViewport(QWidget* parent = nullptr);

    void setSkeleton(std::shared_ptr<Skeleton> skeleton);
    void setHighlightLeaves(bool enabled);
    void setShowAxes(bool enabled);
    void setSelectedJoint(int jointId);
    void setLabeling(std::shared_ptr<const SkeletonLabeling> labeling);
    void setChainHighlights(std::vector<int> chainIdByChildJoint, std::vector<int> selectedChainJointIds, int selectedChainId);
    void setCenterJoint(int jointId);
    void clearCenterJoint();
    void resetCamera();

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    QMatrix4x4 viewMatrix() const;
    QMatrix4x4 projectionMatrix() const;
    QVector3D cameraPosition() const;
    QVector3D originOffset() const;
    QVector3D centeredSkeletonCenter() const;

    std::shared_ptr<Skeleton> m_skeleton;
    SkeletonRenderer m_renderer;
    bool m_highlightLeaves = false;
    bool m_showAxes = true;
    int m_selectedJointId = -1;
    int m_centerJointId = -1;
    int m_selectedChainId = -1;
    std::vector<int> m_chainIdByChildJoint;
    std::vector<int> m_selectedChainJointIds;
    std::shared_ptr<const SkeletonLabeling> m_labeling;
    QVector3D m_target;
    QVector3D m_pan;
    float m_distance = 4.0f;
    float m_sceneRadius = 1.0f;
    float m_yaw = 35.0f;
    float m_pitch = -20.0f;
    QPoint m_lastMousePos;
};
