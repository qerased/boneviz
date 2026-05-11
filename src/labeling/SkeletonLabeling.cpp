#include "SkeletonLabeling.h"

BoneCategory SkeletonLabeling::categoryForJoint(int jointId) const
{
    if (jointId < 0 || jointId >= static_cast<int>(categories.size())) {
        return BoneCategory::Unknown;
    }
    return categories[static_cast<size_t>(jointId)];
}

QString boneCategoryName(BoneCategory category)
{
    switch (category) {
    case BoneCategory::Root:
        return QStringLiteral("Root");
    case BoneCategory::Spine:
        return QStringLiteral("Spine");
    case BoneCategory::Head:
        return QStringLiteral("Head");
    case BoneCategory::Arm:
        return QStringLiteral("Arm");
    case BoneCategory::Hand:
        return QStringLiteral("Hand");
    case BoneCategory::Leg:
        return QStringLiteral("Leg");
    case BoneCategory::Foot:
        return QStringLiteral("Foot");
    case BoneCategory::Wing:
        return QStringLiteral("Wing");
    case BoneCategory::Hair:
        return QStringLiteral("Hair");
    case BoneCategory::Tail:
        return QStringLiteral("Tail");
    case BoneCategory::Unknown:
    default:
        return QStringLiteral("Unknown");
    }
}
