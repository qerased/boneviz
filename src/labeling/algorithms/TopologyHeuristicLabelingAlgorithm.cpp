#include "TopologyHeuristicLabelingAlgorithm.h"

QString TopologyHeuristicLabelingAlgorithm::id() const
{
    return QStringLiteral("topology-heuristic-template");
}

QString TopologyHeuristicLabelingAlgorithm::name() const
{
    return QStringLiteral("Topology Heuristic Template");
}

SkeletonLabeling TopologyHeuristicLabelingAlgorithm::label(const Skeleton& skeleton) const
{
    return { std::vector<BoneCategory>(skeleton.joints.size(), BoneCategory::Unknown) };
}
