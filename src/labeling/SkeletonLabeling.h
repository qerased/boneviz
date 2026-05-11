#pragma once

#include "../Skeleton.h"

#include <QString>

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
