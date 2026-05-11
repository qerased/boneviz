#include "SkeletonLabelingRegistry.h"

#include "algorithms/DiagnosticSemanticLabelingAlgorithm.h"
#include "algorithms/NameHeuristicLabelingAlgorithm.h"
#include "algorithms/NoopLabelingAlgorithm.h"
#include "algorithms/SpatialHeuristicLabelingAlgorithm.h"
#include "algorithms/TopologyHeuristicLabelingAlgorithm.h"

std::vector<std::unique_ptr<SkeletonLabelingAlgorithm>> SkeletonLabelingRegistry::createAlgorithms()
{
    std::vector<std::unique_ptr<SkeletonLabelingAlgorithm>> algorithms;
    algorithms.push_back(std::make_unique<NoopLabelingAlgorithm>());
    algorithms.push_back(std::make_unique<NameHeuristicLabelingAlgorithm>());
    algorithms.push_back(std::make_unique<DiagnosticSemanticLabelingAlgorithm>());
    algorithms.push_back(std::make_unique<SpatialHeuristicLabelingAlgorithm>());
    algorithms.push_back(std::make_unique<TopologyHeuristicLabelingAlgorithm>());
    return algorithms;
}
