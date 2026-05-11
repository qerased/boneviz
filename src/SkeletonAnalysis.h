#pragma once

#include "Skeleton.h"

#include <QQuaternion>
#include <QVector3D>

#include <vector>

enum class SkeletonSide {
    Left,
    Right,
    Center,
    Unknown,
};

enum class ChainStaticRole {
    Centerline,
    Appendage,
    TerminalEffector,
    DigitGroup,
    HeadCandidate,
    TailCandidate,
    Accessory,
    Unknown,
};

enum class ChainMotionRole {
    SupportLimb,
    Manipulator,
    Propulsor,
    BalanceTail,
    SensorHead,
    PassiveSecondary,
    ControlHelper,
    Unknown,
};

enum class ChainFinalRole {
    Centerline,
    SupportLimb,
    Manipulator,
    Propulsor,
    BalanceTail,
    SensorHead,
    PassiveSecondary,
    ControlHelper,
    TerminalEffector,
    Accessory,
    Unknown,
};

struct ChainStaticRoleScores {
    float centerline = 0.0f;
    float appendage = 0.0f;
    float terminalEffector = 0.0f;
    float digitGroup = 0.0f;
    float headCandidate = 0.0f;
    float tailCandidate = 0.0f;
    float accessory = 0.0f;
    float unknown = 1.0f;
};

struct ChainMotionRoleScores {
    float supportLimb = 0.0f;
    float manipulator = 0.0f;
    float propulsor = 0.0f;
    float balanceTail = 0.0f;
    float sensorHead = 0.0f;
    float passiveSecondary = 0.0f;
    float controlHelper = 0.0f;
    float unknown = 1.0f;
};

struct ChainFinalRoleScores {
    float centerline = 0.0f;
    float supportLimb = 0.0f;
    float manipulator = 0.0f;
    float propulsor = 0.0f;
    float balanceTail = 0.0f;
    float sensorHead = 0.0f;
    float passiveSecondary = 0.0f;
    float controlHelper = 0.0f;
    float terminalEffector = 0.0f;
    float accessory = 0.0f;
    float unknown = 1.0f;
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
    int pairId = -1;
    float pairConfidence = 0.0f;
    float centerlineScore = 0.0f;
    bool isCenterlineCandidate = false;
    SkeletonSide side = SkeletonSide::Unknown;
    ChainStaticRoleScores staticRoleScores;
    ChainStaticRole staticTopRole = ChainStaticRole::Unknown;
    ChainStaticRole staticSecondRole = ChainStaticRole::Unknown;
    float staticConfidence = 0.0f;
    float staticSecondConfidence = 0.0f;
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

struct SkeletonAnalysisResult {
    std::vector<SkeletonAnalysisBone> bones;
    std::vector<SkeletonAnalysisChain> chains;
    SkeletonSymmetryResult symmetry;
};

struct SkeletonMotionFrame {
    double timeSeconds = 0.0;
    std::vector<QVector3D> globalJointPositions;
    std::vector<QQuaternion> globalJointRotations;
    std::vector<QVector3D> rootRelativeJointPositions;
    std::vector<QVector3D> jointVelocities;
    std::vector<QVector3D> jointAccelerations;
};

struct SkeletonMotionAnalysis {
    bool hasAnimation = false;
    size_t animationIndex = 0;
    int sampleCount = 0;
    double durationSeconds = 0.0;
    float rootDisplacement = 0.0f;
    float maxRootRelativeDisplacement = 0.0f;
    std::vector<SkeletonMotionFrame> frames;
};

struct ChainMotionFeatures {
    int chainId = -1;
    float endpointAmplitude = 0.0f;
    float endpointPathLength = 0.0f;
    float meanEndpointVelocity = 0.0f;
    float angularRangeDegrees = 0.0f;
    float contactRatio = 0.0f;
    float contactDurationSeconds = 0.0f;
    int contactSegments = 0;
    float firstContactPhase = -1.0f;
    ChainMotionRoleScores motionRoleScores;
    ChainMotionRole motionTopRole = ChainMotionRole::Unknown;
    ChainMotionRole motionSecondRole = ChainMotionRole::Unknown;
    float motionConfidence = 0.0f;
    float motionSecondConfidence = 0.0f;
    ChainFinalRoleScores finalRoleScores;
    ChainFinalRole finalTopRole = ChainFinalRole::Unknown;
    ChainFinalRole finalSecondRole = ChainFinalRole::Unknown;
    float finalConfidence = 0.0f;
    float finalSecondConfidence = 0.0f;
    float finalTopGap = 0.0f;
    float evidenceConflict = 0.0f;
};

const char* skeletonSideName(SkeletonSide side);
const char* chainStaticRoleName(ChainStaticRole role);
const char* chainMotionRoleName(ChainMotionRole role);
const char* chainFinalRoleName(ChainFinalRole role);

class SkeletonAnalysis {
public:
    static SkeletonAnalysisResult analyze(const Skeleton& skeleton);
    static std::vector<QVector3D> computeGlobalRestPositions(const Skeleton& skeleton);
    static std::vector<SkeletonAnalysisBone> buildBones(const Skeleton& skeleton);
    static std::vector<SkeletonAnalysisChain> decomposeChains(const Skeleton& skeleton);
    static SkeletonSymmetryResult estimateSymmetry(const Skeleton& skeleton, const std::vector<SkeletonAnalysisChain>& chains);
    static SkeletonMotionAnalysis sampleMotion(const Skeleton& skeleton, size_t animationIndex, int sampleCount = 60);
    static std::vector<ChainMotionFeatures> computeChainMotionFeatures(const std::vector<SkeletonAnalysisChain>& chains,
                                                                       const SkeletonMotionAnalysis& motion);
};
