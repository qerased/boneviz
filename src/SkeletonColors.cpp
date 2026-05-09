#include "SkeletonColors.h"

QColor SkeletonColors::jointColor(const Joint& joint, const SkeletonColorState& state)
{
    if (joint.id == state.selectedJointId) {
        return QColor::fromRgbF(1.0f, 0.82f, 0.18f);
    }
    if (joint.parentId < 0) {
        return QColor::fromRgbF(0.20f, 0.78f, 1.0f);
    }
    if (state.highlightLeaves && joint.isLeaf) {
        return QColor::fromRgbF(1.0f, 0.22f, 0.30f);
    }
    return QColor::fromRgbF(0.90f, 0.93f, 0.95f);
}

QColor SkeletonColors::edgeColor(const Joint& child, const SkeletonColorState& state)
{
    if (child.id == state.selectedJointId) {
        return QColor::fromRgbF(1.0f, 0.82f, 0.18f);
    }
    if (state.highlightLeaves && child.isLeaf) {
        return QColor::fromRgbF(1.0f, 0.22f, 0.30f);
    }
    return QColor::fromRgbF(0.62f, 0.68f, 0.72f);
}

QColor SkeletonColors::backgroundColor()
{
    return QColor::fromRgbF(0.07f, 0.08f, 0.09f);
}
