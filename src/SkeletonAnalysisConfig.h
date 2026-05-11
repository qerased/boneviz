#pragma once

namespace SkeletonAnalysisConfig {
inline constexpr int defaultDefaultMotionSampleCount = 60;
inline constexpr float defaultCenterlineMinScore = 0.25f;
inline constexpr float defaultCenterlineCandidateRatio = 0.70f;
inline constexpr float defaultCenterlineTerminalPenalty = 0.70f;
inline constexpr float defaultReliableSymmetryConfidence = 0.35f;
inline constexpr float defaultSymmetryCenterEpsilonDiagonalFactor = 0.035f;
inline constexpr float defaultPairMinConfidence = 0.55f;
inline constexpr float defaultGroundHeightPercentile = 0.05f;
inline constexpr float defaultContactHeightChainLengthFactor = 0.10f;
inline constexpr float defaultContactVelocityChainLengthFactor = 2.0f;
inline constexpr float defaultProjectionConflictThreshold = 0.45f;
inline constexpr float defaultProjectionConflictConfidenceThreshold = 0.35f;
inline constexpr float defaultProjectionMinConfidence = 0.16f;
inline constexpr float defaultProjectionMinTopGap = 0.06f;
inline constexpr float defaultStaticProjectionMinConfidence = 0.16f;

inline int defaultMotionSampleCount = defaultDefaultMotionSampleCount;
inline float centerlineMinScore = defaultCenterlineMinScore;
inline float centerlineCandidateRatio = defaultCenterlineCandidateRatio;
inline float centerlineTerminalPenalty = defaultCenterlineTerminalPenalty;
inline float reliableSymmetryConfidence = defaultReliableSymmetryConfidence;
inline float symmetryCenterEpsilonDiagonalFactor = defaultSymmetryCenterEpsilonDiagonalFactor;
inline float pairMinConfidence = defaultPairMinConfidence;
inline float groundHeightPercentile = defaultGroundHeightPercentile;
inline float contactHeightChainLengthFactor = defaultContactHeightChainLengthFactor;
inline float contactVelocityChainLengthFactor = defaultContactVelocityChainLengthFactor;
inline float projectionConflictThreshold = defaultProjectionConflictThreshold;
inline float projectionConflictConfidenceThreshold = defaultProjectionConflictConfidenceThreshold;
inline float projectionMinConfidence = defaultProjectionMinConfidence;
inline float projectionMinTopGap = defaultProjectionMinTopGap;
inline float staticProjectionMinConfidence = defaultStaticProjectionMinConfidence;

inline void resetToDefaults()
{
    defaultMotionSampleCount = defaultDefaultMotionSampleCount;
    centerlineMinScore = defaultCenterlineMinScore;
    centerlineCandidateRatio = defaultCenterlineCandidateRatio;
    centerlineTerminalPenalty = defaultCenterlineTerminalPenalty;
    reliableSymmetryConfidence = defaultReliableSymmetryConfidence;
    symmetryCenterEpsilonDiagonalFactor = defaultSymmetryCenterEpsilonDiagonalFactor;
    pairMinConfidence = defaultPairMinConfidence;
    groundHeightPercentile = defaultGroundHeightPercentile;
    contactHeightChainLengthFactor = defaultContactHeightChainLengthFactor;
    contactVelocityChainLengthFactor = defaultContactVelocityChainLengthFactor;
    projectionConflictThreshold = defaultProjectionConflictThreshold;
    projectionConflictConfidenceThreshold = defaultProjectionConflictConfidenceThreshold;
    projectionMinConfidence = defaultProjectionMinConfidence;
    projectionMinTopGap = defaultProjectionMinTopGap;
    staticProjectionMinConfidence = defaultStaticProjectionMinConfidence;
}
}
