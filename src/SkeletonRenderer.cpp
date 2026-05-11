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

QColor chainColor(int chainId)
{
    static const QColor colors[] = {
        QColor::fromRgbF(0.96f, 0.37f, 0.31f),
        QColor::fromRgbF(0.30f, 0.70f, 1.00f),
        QColor::fromRgbF(0.42f, 0.86f, 0.43f),
        QColor::fromRgbF(1.00f, 0.76f, 0.25f),
        QColor::fromRgbF(0.74f, 0.50f, 1.00f),
        QColor::fromRgbF(0.25f, 0.90f, 0.82f),
        QColor::fromRgbF(1.00f, 0.47f, 0.74f),
        QColor::fromRgbF(0.82f, 0.88f, 0.35f),
        QColor::fromRgbF(0.95f, 0.57f, 0.28f),
        QColor::fromRgbF(0.56f, 0.70f, 1.00f),
    };
    return colors[static_cast<size_t>(chainId) % std::size(colors)];
}

bool containsJoint(const std::vector<int>& jointIds, int jointId)
{
    return std::find(jointIds.begin(), jointIds.end(), jointId) != jointIds.end();
}
}

void SkeletonRenderer::render(QOpenGLFunctions*,
                              const Skeleton& skeleton,
                              const QMatrix4x4& projection,
                              const QMatrix4x4& view,
                              bool highlightLeaves,
                              int selectedJointId,
                              std::shared_ptr<const SkeletonLabeling> labeling,
                              const std::vector<int>& chainIdByChildJoint,
                              const std::vector<int>& selectedChainJointIds,
                              int selectedChainId,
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

        QColor color = SkeletonColors::edgeColor(joint, colorState);
        if (joint.id >= 0 && joint.id < static_cast<int>(chainIdByChildJoint.size())) {
            const int chainId = chainIdByChildJoint[static_cast<size_t>(joint.id)];
            if (chainId >= 0) {
                color = chainColor(chainId);
            }
            if (chainId == selectedChainId) {
                color = QColor::fromRgbF(1.0f, 1.0f, 1.0f);
            }
        }

        setColor(color);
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
        QColor color = SkeletonColors::jointColor(joint, colorState);
        if (containsJoint(selectedChainJointIds, joint.id)) {
            color = QColor::fromRgbF(1.0f, 1.0f, 1.0f);
        }
        setColor(color);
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
