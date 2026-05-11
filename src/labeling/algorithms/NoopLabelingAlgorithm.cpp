#include "NoopLabelingAlgorithm.h"

QString NoopLabelingAlgorithm::id() const
{
    return QStringLiteral("none");
}

QString NoopLabelingAlgorithm::name() const
{
    return QStringLiteral("No Labeling");
}

SkeletonLabeling NoopLabelingAlgorithm::label(const Skeleton& skeleton) const
{
    return { std::vector<BoneCategory>(skeleton.joints.size(), BoneCategory::Unknown) };
}
