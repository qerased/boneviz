#pragma once

#include "Skeleton.h"
#include "labeling/SkeletonLabeling.h"

#include <QColor>

#include <memory>

struct SkeletonColorState {
    bool highlightLeaves = false;
    int selectedJointId = -1;
    std::shared_ptr<const SkeletonLabeling> labeling;
};

class SkeletonColors {
public:
    static QColor jointColor(const Joint& joint, const SkeletonColorState& state);
    static QColor edgeColor(const Joint& child, const SkeletonColorState& state);
    static QColor categoryColor(BoneCategory category);
    static QColor backgroundColor();
};
