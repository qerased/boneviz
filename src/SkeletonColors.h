#pragma once

#include "Skeleton.h"

#include <QColor>

struct SkeletonColorState {
    bool highlightLeaves = false;
    int selectedJointId = -1;
};

class SkeletonColors {
public:
    static QColor jointColor(const Joint& joint, const SkeletonColorState& state);
    static QColor edgeColor(const Joint& child, const SkeletonColorState& state);
    static QColor backgroundColor();
};
