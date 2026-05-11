#pragma once

#include "Skeleton.h"
#include "labeling/SkeletonLabeling.h"

#include <QMatrix4x4>

#include <memory>
#include <vector>

class QOpenGLFunctions;

class SkeletonRenderer {
public:
    void render(QOpenGLFunctions* functions,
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
                const QVector3D& originOffset);

private:
    void drawRootAxes(QOpenGLFunctions* functions, const QVector3D& rootPosition, float radius);
};
