#pragma once

#include "SkeletonLabelingAlgorithm.h"

#include <memory>
#include <vector>

class SkeletonLabelingRegistry {
public:
    static std::vector<std::unique_ptr<SkeletonLabelingAlgorithm>> createAlgorithms();
};
