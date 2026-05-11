#pragma once

#include "Skeleton.h"

#include <QVector3D>

#include <vector>

enum class SkeletonSide {
    Left,
    Right,
    Center,
    Unknown,
};

struct SkeletonAnalysisBone {
    int id = -1;
    int parentJointId = -1;
    int childJointId = -1;
    QVector3D restVector;
    QVector3D restDirection;
    float length = 0.0f;
};

struct SkeletonAnalysisChain {
    int id = -1;
    int startJointId = -1;
    int endJointId = -1;
    std::vector<int> jointIds;
    std::vector<int> boneIds;
    float length = 0.0f;
    int boneCount = 0;
    bool isTerminal = false;
    int subtreeSize = 0;
    int distanceToRoot = 0;
    float centerlineScore = 0.0f;
    bool isCenterlineCandidate = false;
    SkeletonSide side = SkeletonSide::Unknown;
    QVector3D meanDirection;
    QVector3D boundsMin;
    QVector3D boundsMax;
};

struct SkeletonSymmetryResult {
    QVector3D planeNormal;
    float planeOffset = 0.0f;
    float mirrorError = 0.0f;
    float confidence = 0.0f;
    std::vector<SkeletonSide> jointSides;
    std::vector<SkeletonSide> chainSides;
};

const char* skeletonSideName(SkeletonSide side);

class SkeletonAnalysis {
public:
    static std::vector<QVector3D> computeGlobalRestPositions(const Skeleton& skeleton);
    static std::vector<SkeletonAnalysisBone> buildBones(const Skeleton& skeleton);
    static std::vector<SkeletonAnalysisChain> decomposeChains(const Skeleton& skeleton);
    static SkeletonSymmetryResult estimateSymmetry(const Skeleton& skeleton, const std::vector<SkeletonAnalysisChain>& chains);
};
