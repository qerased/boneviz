#include "DiagnosticSemanticLabelingAlgorithm.h"

#include "../../SkeletonAnalysis.h"
#include "../../SkeletonAnalysisConfig.h"

#include <algorithm>

namespace {
BoneCategory categoryForChainPosition(ChainFinalRole role, float t)
{
    switch (role) {
    case ChainFinalRole::Centerline:
        return BoneCategory::Spine;
    case ChainFinalRole::SupportLimb:
        return t >= 0.72f ? BoneCategory::Foot : BoneCategory::Leg;
    case ChainFinalRole::Manipulator:
        return t >= 0.72f ? BoneCategory::Hand : BoneCategory::Arm;
    case ChainFinalRole::Propulsor:
        return BoneCategory::Wing;
    case ChainFinalRole::BalanceTail:
        return BoneCategory::Tail;
    case ChainFinalRole::SensorHead:
        return BoneCategory::Head;
    case ChainFinalRole::TerminalEffector:
        return t >= 0.66f ? BoneCategory::Hand : BoneCategory::Unknown;
    case ChainFinalRole::Accessory:
    case ChainFinalRole::PassiveSecondary:
    case ChainFinalRole::ControlHelper:
    case ChainFinalRole::Unknown:
    default:
        return BoneCategory::Unknown;
    }
}

BoneCategory categoryForStaticChainPosition(ChainStaticRole role, float t)
{
    switch (role) {
    case ChainStaticRole::Centerline:
        return BoneCategory::Spine;
    case ChainStaticRole::Appendage:
        return t >= 0.72f ? BoneCategory::Hand : BoneCategory::Arm;
    case ChainStaticRole::TerminalEffector:
        return t >= 0.72f ? BoneCategory::Hand : BoneCategory::Unknown;
    case ChainStaticRole::HeadCandidate:
        return BoneCategory::Head;
    case ChainStaticRole::TailCandidate:
        return BoneCategory::Tail;
    case ChainStaticRole::Accessory:
    case ChainStaticRole::DigitGroup:
    case ChainStaticRole::Unknown:
    default:
        return BoneCategory::Unknown;
    }
}

bool shouldProject(const ChainMotionFeatures& features)
{
    if (features.finalTopRole == ChainFinalRole::Unknown) {
        return false;
    }
    if (features.evidenceConflict >= SkeletonAnalysisConfig::projectionConflictThreshold &&
        features.finalConfidence < SkeletonAnalysisConfig::projectionConflictConfidenceThreshold) {
        return false;
    }
    return features.finalConfidence >= SkeletonAnalysisConfig::projectionMinConfidence ||
        features.finalTopGap >= SkeletonAnalysisConfig::projectionMinTopGap;
}

bool shouldProjectStatic(const SkeletonAnalysisChain& chain)
{
    if (chain.staticTopRole == ChainStaticRole::Unknown) {
        return false;
    }
    return chain.staticConfidence >= SkeletonAnalysisConfig::staticProjectionMinConfidence;
}

const ChainMotionFeatures* featuresForChain(const std::vector<ChainMotionFeatures>& features, int chainId)
{
    auto it = std::find_if(features.begin(), features.end(), [chainId](const auto& item) {
        return item.chainId == chainId;
    });
    return it == features.end() ? nullptr : &*it;
}
}

QString DiagnosticSemanticLabelingAlgorithm::id() const
{
    return QStringLiteral("diagnostic-semantic");
}

QString DiagnosticSemanticLabelingAlgorithm::name() const
{
    return QStringLiteral("Diagnostic Semantic");
}

SkeletonLabeling DiagnosticSemanticLabelingAlgorithm::label(const Skeleton& skeleton) const
{
    SkeletonLabeling labeling;
    labeling.categories.assign(skeleton.joints.size(), BoneCategory::Unknown);
    if (skeleton.joints.empty()) {
        return labeling;
    }

    labeling.categories.front() = BoneCategory::Root;

    const std::vector<SkeletonAnalysisChain> chains = SkeletonAnalysis::decomposeChains(skeleton);
    const SkeletonMotionAnalysis motion = SkeletonAnalysis::sampleMotion(
        skeleton,
        0,
        SkeletonAnalysisConfig::defaultMotionSampleCount);
    const std::vector<ChainMotionFeatures> motionFeatures = SkeletonAnalysis::computeChainMotionFeatures(chains, motion);

    for (const auto& chain : chains) {
        const ChainMotionFeatures* features = featuresForChain(motionFeatures, chain.id);
        const bool useMotionProjection = features && shouldProject(*features);
        const bool useStaticProjection = !useMotionProjection && shouldProjectStatic(chain);
        if (!useMotionProjection && !useStaticProjection) {
            continue;
        }

        const int segmentCount = std::max(static_cast<int>(chain.jointIds.size()) - 1, 1);
        for (int i = 0; i < static_cast<int>(chain.jointIds.size()); ++i) {
            const int jointId = chain.jointIds[static_cast<size_t>(i)];
            if (jointId < 0 || jointId >= static_cast<int>(labeling.categories.size())) {
                continue;
            }
            if (jointId == 0) {
                labeling.categories[static_cast<size_t>(jointId)] = BoneCategory::Root;
                continue;
            }

            const float t = static_cast<float>(i) / static_cast<float>(segmentCount);
            const BoneCategory category = useMotionProjection
                ? categoryForChainPosition(features->finalTopRole, t)
                : categoryForStaticChainPosition(chain.staticTopRole, t);
            if (category != BoneCategory::Unknown) {
                labeling.categories[static_cast<size_t>(jointId)] = category;
            }
        }
    }

    return labeling;
}
