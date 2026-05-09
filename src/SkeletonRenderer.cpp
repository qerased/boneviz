#include "SkeletonRenderer.h"

#include <QOpenGLFunctions>

#if defined(Q_OS_MACOS)
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif

#include <algorithm>

namespace {
void setColor(float r, float g, float b)
{
    glColor3f(r, g, b);
}

QVector3D shiftedPosition(const Joint& joint, const QVector3D& originOffset)
{
    return joint.globalPosition - originOffset;
}
}

void SkeletonRenderer::render(QOpenGLFunctions*,
                              const Skeleton& skeleton,
                              const QMatrix4x4& projection,
                              const QMatrix4x4& view,
                              bool highlightLeaves,
                              int selectedJointId,
                              bool showAxes,
                              const QVector3D& originOffset)
{
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(projection.constData());
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(view.constData());

    glEnable(GL_DEPTH_TEST);

    glLineWidth(2.0f);
    glBegin(GL_LINES);
    setColor(0.62f, 0.68f, 0.72f);
    for (const auto& joint : skeleton.joints) {
        if (joint.parentId < 0 || joint.parentId >= static_cast<int>(skeleton.joints.size())) {
            continue;
        }

        const auto& parent = skeleton.joints[static_cast<size_t>(joint.parentId)];
        const QVector3D parentPosition = shiftedPosition(parent, originOffset);
        const QVector3D jointPosition = shiftedPosition(joint, originOffset);
        glVertex3f(parentPosition.x(), parentPosition.y(), parentPosition.z());
        glVertex3f(jointPosition.x(), jointPosition.y(), jointPosition.z());
    }
    glEnd();

    glPointSize(8.0f);
    glBegin(GL_POINTS);
    for (const auto& joint : skeleton.joints) {
        if (joint.id == selectedJointId) {
            setColor(1.0f, 0.82f, 0.18f);
        } else if (joint.parentId < 0) {
            setColor(0.20f, 0.78f, 1.0f);
        } else if (highlightLeaves && joint.isLeaf) {
            setColor(1.0f, 0.22f, 0.30f);
        } else {
            setColor(0.90f, 0.93f, 0.95f);
        }

        const QVector3D jointPosition = shiftedPosition(joint, originOffset);
        glVertex3f(jointPosition.x(), jointPosition.y(), jointPosition.z());
    }
    glEnd();

    if (showAxes && !skeleton.joints.empty()) {
        drawRootAxes(nullptr, shiftedPosition(skeleton.joints.front(), originOffset), skeleton.radius());
    }
}

void SkeletonRenderer::drawRootAxes(QOpenGLFunctions*, const QVector3D& rootPosition, float radius)
{
    const float length = std::max(radius * 0.18f, 0.05f);
    const QVector3D p = rootPosition;

    glLineWidth(3.0f);
    glBegin(GL_LINES);
    setColor(1.0f, 0.20f, 0.20f);
    glVertex3f(p.x(), p.y(), p.z());
    glVertex3f(p.x() + length, p.y(), p.z());

    setColor(0.25f, 0.85f, 0.25f);
    glVertex3f(p.x(), p.y(), p.z());
    glVertex3f(p.x(), p.y() + length, p.z());

    setColor(0.25f, 0.45f, 1.0f);
    glVertex3f(p.x(), p.y(), p.z());
    glVertex3f(p.x(), p.y(), p.z() + length);
    glEnd();
}
