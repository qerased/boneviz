#include "SkeletonColors.h"

QColor SkeletonColors::jointColor(const Joint& joint, const SkeletonColorState& state)
{
    if (joint.id == state.selectedJointId) {
        return QColor::fromRgbF(1.0f, 0.82f, 0.18f);
    }
    if (state.highlightLeaves && joint.isLeaf) {
        return QColor::fromRgbF(1.0f, 0.22f, 0.30f);
    }
    if (state.labeling) {
        return categoryColor(state.labeling->categoryForJoint(joint.id));
    }
    if (joint.parentId < 0) {
        return QColor::fromRgbF(0.20f, 0.78f, 1.0f);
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
    if (state.labeling) {
        return categoryColor(state.labeling->categoryForJoint(child.id)).darker(115);
    }
    return QColor::fromRgbF(0.62f, 0.68f, 0.72f);
}

QColor SkeletonColors::backgroundColor()
{
    return QColor::fromRgbF(0.07f, 0.08f, 0.09f);
}

QColor SkeletonColors::categoryColor(BoneCategory category)
{
    switch (category) {
    case BoneCategory::Root:
        return QColor::fromRgbF(0.20f, 0.78f, 1.0f);
    case BoneCategory::Spine:
        return QColor::fromRgbF(0.75f, 0.78f, 0.84f);
    case BoneCategory::Head:
        return QColor::fromRgbF(0.98f, 0.68f, 0.30f);
    case BoneCategory::Arm:
        return QColor::fromRgbF(0.30f, 0.78f, 0.46f);
    case BoneCategory::Hand:
        return QColor::fromRgbF(0.52f, 0.88f, 0.60f);
    case BoneCategory::Leg:
        return QColor::fromRgbF(0.46f, 0.56f, 1.0f);
    case BoneCategory::Foot:
        return QColor::fromRgbF(0.62f, 0.70f, 1.0f);
    case BoneCategory::Wing:
        return QColor::fromRgbF(0.72f, 0.45f, 1.0f);
    case BoneCategory::Hair:
        return QColor::fromRgbF(1.0f, 0.45f, 0.70f);
    case BoneCategory::Tail:
        return QColor::fromRgbF(0.90f, 0.76f, 0.26f);
    case BoneCategory::Unknown:
    default:
        return QColor::fromRgbF(0.90f, 0.93f, 0.95f);
    }
}
