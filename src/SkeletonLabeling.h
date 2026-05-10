#pragma once

#include "Skeleton.h"

#include <QString>

#include <memory>
#include <vector>

enum class BoneCategory {
    Unknown,
    Root,
    Spine,
    Head,
    Arm,
    Hand,
    Leg,
    Foot,
    Wing,
    Hair,
    Tail,
};

struct SkeletonLabeling {
    std::vector<BoneCategory> categories;

    BoneCategory categoryForJoint(int jointId) const;
};

QString boneCategoryName(BoneCategory category);

class SkeletonLabelingAlgorithm {
public:
    virtual ~SkeletonLabelingAlgorithm() = default;

    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual SkeletonLabeling label(const Skeleton& skeleton) const = 0;
};

class NoopLabelingAlgorithm final : public SkeletonLabelingAlgorithm {
public:
    QString id() const override;
    QString name() const override;
    SkeletonLabeling label(const Skeleton& skeleton) const override;
};

class NameHeuristicLabelingAlgorithm final : public SkeletonLabelingAlgorithm {
public:
    QString id() const override;
    QString name() const override;
    SkeletonLabeling label(const Skeleton& skeleton) const override;
};

class SkeletonLabelingRegistry {
public:
    static std::vector<std::unique_ptr<SkeletonLabelingAlgorithm>> createAlgorithms();
};
