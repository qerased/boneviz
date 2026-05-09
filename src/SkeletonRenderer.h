#pragma once

#include "Skeleton.h"

#include <QMatrix4x4>

class QOpenGLFunctions;

class SkeletonRenderer {
public:
    void render(QOpenGLFunctions* functions,
                const Skeleton& skeleton,
                const QMatrix4x4& projection,
                const QMatrix4x4& view,
                bool highlightLeaves,
                int selectedJointId,
                bool showAxes,
                const QVector3D& originOffset);

private:
    void drawRootAxes(QOpenGLFunctions* functions, const QVector3D& rootPosition, float radius);
};
