#pragma once

#include "Skeleton.h"

#include <QString>
#include <QStringList>
#include <QVector3D>

#include <vector>

struct SkeletonDiagnosticsReport {
    int jointCount = 0;
    int boneCount = 0;
    int rootCount = 0;
    int leafCount = 0;
    int animationCount = 0;
    float shortestBoneLength = 0.0f;
    float longestBoneLength = 0.0f;
    QVector3D boundsMin;
    QVector3D boundsMax;
    QVector3D boundsSize;
    float radius = 0.0f;
    QVector3D symmetryPlaneNormal;
    float symmetryPlaneOffset = 0.0f;
    float symmetryMirrorError = 0.0f;
    float symmetryConfidence = 0.0f;
    bool hasMotionSamples = false;
    int motionSampleCount = 0;
    double motionDurationSeconds = 0.0;
    float motionRootDisplacement = 0.0f;
    float motionMaxRootRelativeDisplacement = 0.0f;
    std::vector<int> rootJointIds;
    QStringList warnings;
    QStringList animationSummaries;

    bool hasWarnings() const;
    QString toText() const;
};

class SkeletonDiagnostics {
public:
    static SkeletonDiagnosticsReport analyze(const Skeleton& skeleton);
};
