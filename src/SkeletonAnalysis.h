#pragma once

#include "Skeleton.h"

#include <QVector3D>

#include <vector>

struct SkeletonAnalysisBone {
    int id = -1;
    int parentJointId = -1;
    int childJointId = -1;
    QVector3D restVector;
    QVector3D restDirection;
    float length = 0.0f;
};

class SkeletonAnalysis {
public:
    static std::vector<QVector3D> computeGlobalRestPositions(const Skeleton& skeleton);
    static std::vector<SkeletonAnalysisBone> buildBones(const Skeleton& skeleton);
};
