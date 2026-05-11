#pragma once

#include "../SkeletonLabelingAlgorithm.h"

class DiagnosticSemanticLabelingAlgorithm final : public SkeletonLabelingAlgorithm {
public:
    QString id() const override;
    QString name() const override;
    SkeletonLabeling label(const Skeleton& skeleton) const override;
};
