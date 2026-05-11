#pragma once

#include "SkeletonLabeling.h"

class SkeletonLabelingAlgorithm {
public:
    virtual ~SkeletonLabelingAlgorithm() = default;

    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual SkeletonLabeling label(const Skeleton& skeleton) const = 0;
};
