#include "SpatialHeuristicLabelingAlgorithm.h"

QString SpatialHeuristicLabelingAlgorithm::id() const
{
    return QStringLiteral("spatial-heuristic-template");
}

QString SpatialHeuristicLabelingAlgorithm::name() const
{
    return QStringLiteral("Spatial Heuristic Template");
}

SkeletonLabeling SpatialHeuristicLabelingAlgorithm::label(const Skeleton& skeleton) const
{
    return { std::vector<BoneCategory>(skeleton.joints.size(), BoneCategory::Unknown) };
}
