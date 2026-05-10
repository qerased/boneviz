#include "SkeletonRenderer.h"

#include "SkeletonColors.h"

#include <QOpenGLFunctions>

#if defined(Q_OS_MACOS)
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif

#include <algorithm>

namespace {
void setColor(const QColor& color)
{
    glColor3f(color.redF(), color.greenF(), color.blueF());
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
                              std::shared_ptr<const SkeletonLabeling> labeling,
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
    const SkeletonColorState colorState { highlightLeaves, selectedJointId, std::move(labeling) };
    for (const auto& joint : skeleton.joints) {
        if (joint.parentId < 0 || joint.parentId >= static_cast<int>(skeleton.joints.size())) {
            continue;
        }

        setColor(SkeletonColors::edgeColor(joint, colorState));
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
        setColor(SkeletonColors::jointColor(joint, colorState));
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
    setColor(QColor::fromRgbF(1.0f, 0.20f, 0.20f));
    glVertex3f(p.x(), p.y(), p.z());
    glVertex3f(p.x() + length, p.y(), p.z());

    setColor(QColor::fromRgbF(0.25f, 0.85f, 0.25f));
    glVertex3f(p.x(), p.y(), p.z());
    glVertex3f(p.x(), p.y() + length, p.z());

    setColor(QColor::fromRgbF(0.25f, 0.45f, 1.0f));
    glVertex3f(p.x(), p.y(), p.z());
    glVertex3f(p.x(), p.y(), p.z() + length);
    glEnd();
}
