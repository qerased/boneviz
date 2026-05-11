#include "SkeletonDiagnostics.h"

#include "SkeletonAnalysis.h"
#include "SkeletonAnalysisConfig.h"

#include <QStringList>

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace {
QString vectorToText(const QVector3D& value)
{
    return QStringLiteral("(%1, %2, %3)")
        .arg(value.x(), 0, 'f', 3)
        .arg(value.y(), 0, 'f', 3)
        .arg(value.z(), 0, 'f', 3);
}

QString idsToText(const std::vector<int>& ids)
{
    QStringList parts;
    parts.reserve(static_cast<qsizetype>(ids.size()));
    for (const int id : ids) {
        parts.push_back(QString::number(id));
    }
    return parts.join(QStringLiteral(", "));
}
}

bool SkeletonDiagnosticsReport::hasWarnings() const
{
    return !warnings.empty();
}

QString SkeletonDiagnosticsReport::toText() const
{
    QStringList lines;
    lines << QStringLiteral("Skeleton");
    lines << QStringLiteral("  Joints: %1").arg(jointCount);
    lines << QStringLiteral("  Bones: %1").arg(boneCount);
    lines << QStringLiteral("  Roots: %1%2")
                 .arg(rootCount)
                 .arg(rootJointIds.empty()
                          ? QString()
                          : QStringLiteral(" [%1]").arg(idsToText(rootJointIds)));
    lines << QStringLiteral("  Leaves: %1").arg(leafCount);
    lines << QStringLiteral("  Animations: %1").arg(animationCount);
    lines << QStringLiteral("  Bounds min: %1").arg(vectorToText(boundsMin));
    lines << QStringLiteral("  Bounds max: %1").arg(vectorToText(boundsMax));
    lines << QStringLiteral("  Bounds size: %1").arg(vectorToText(boundsSize));
    lines << QStringLiteral("  Radius: %1").arg(radius, 0, 'f', 3);
    lines << QStringLiteral("  Shortest bone: %1").arg(shortestBoneLength, 0, 'f', 6);
    lines << QStringLiteral("  Longest bone: %1").arg(longestBoneLength, 0, 'f', 6);
    lines << QString();
    lines << QStringLiteral("Symmetry");
    lines << QStringLiteral("  Plane normal: %1").arg(vectorToText(symmetryPlaneNormal));
    lines << QStringLiteral("  Plane offset: %1").arg(symmetryPlaneOffset, 0, 'f', 3);
    lines << QStringLiteral("  Mirror error: %1").arg(symmetryMirrorError, 0, 'f', 4);
    lines << QStringLiteral("  Confidence: %1").arg(symmetryConfidence, 0, 'f', 3);

    lines << QString();
    lines << QStringLiteral("Motion Sampling");
    if (hasMotionSamples) {
        lines << QStringLiteral("  Animation index: 0");
        lines << QStringLiteral("  Samples: %1").arg(motionSampleCount);
        lines << QStringLiteral("  Duration: %1s").arg(motionDurationSeconds, 0, 'f', 3);
        lines << QStringLiteral("  Root displacement: %1").arg(motionRootDisplacement, 0, 'f', 3);
        lines << QStringLiteral("  Max root-relative displacement: %1").arg(motionMaxRootRelativeDisplacement, 0, 'f', 3);
    } else {
        lines << QStringLiteral("  None");
    }

    if (!animationSummaries.empty()) {
        lines << QString();
        lines << QStringLiteral("Animations");
        for (const auto& summary : animationSummaries) {
            lines << QStringLiteral("  %1").arg(summary);
        }
    }

    lines << QString();
    lines << QStringLiteral("Warnings");
    if (warnings.empty()) {
        lines << QStringLiteral("  None");
    } else {
        for (const auto& warning : warnings) {
            lines << QStringLiteral("  - %1").arg(warning);
        }
    }

    return lines.join(QStringLiteral("\n"));
}

SkeletonDiagnosticsReport SkeletonDiagnostics::analyze(const Skeleton& skeleton)
{
    SkeletonDiagnosticsReport report;
    report.jointCount = static_cast<int>(skeleton.joints.size());
    report.animationCount = static_cast<int>(skeleton.animations.size());
    report.radius = skeleton.radius();
    const std::vector<SkeletonAnalysisBone> bones = SkeletonAnalysis::buildBones(skeleton);
    report.boneCount = static_cast<int>(bones.size());
    const std::vector<SkeletonAnalysisChain> chains = SkeletonAnalysis::decomposeChains(skeleton);
    const SkeletonSymmetryResult symmetry = SkeletonAnalysis::estimateSymmetry(skeleton, chains);
    report.symmetryPlaneNormal = symmetry.planeNormal;
    report.symmetryPlaneOffset = symmetry.planeOffset;
    report.symmetryMirrorError = symmetry.mirrorError;
    report.symmetryConfidence = symmetry.confidence;
    const SkeletonMotionAnalysis motion = SkeletonAnalysis::sampleMotion(
        skeleton,
        0,
        SkeletonAnalysisConfig::defaultMotionSampleCount);
    report.hasMotionSamples = motion.hasAnimation;
    report.motionSampleCount = motion.sampleCount;
    report.motionDurationSeconds = motion.durationSeconds;
    report.motionRootDisplacement = motion.rootDisplacement;
    report.motionMaxRootRelativeDisplacement = motion.maxRootRelativeDisplacement;

    if (skeleton.joints.empty()) {
        report.warnings << QStringLiteral("Skeleton has no joints.");
        return report;
    }

    QVector3D minPoint(std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max());
    QVector3D maxPoint(std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest());

    std::unordered_map<std::string, std::vector<int>> idsByName;
    idsByName.reserve(skeleton.joints.size());
    std::vector<int> childReferenceCounts(skeleton.joints.size(), 0);

    for (size_t index = 0; index < skeleton.joints.size(); ++index) {
        const auto& joint = skeleton.joints[index];

        if (joint.id != static_cast<int>(index)) {
            report.warnings << QStringLiteral("Joint at row %1 has id %2.").arg(index).arg(joint.id);
        }

        if (joint.name.empty()) {
            report.warnings << QStringLiteral("Joint %1 has an empty name.").arg(joint.id);
        } else {
            idsByName[joint.name].push_back(joint.id);
        }

        if (joint.parentId < 0) {
            report.rootJointIds.push_back(joint.id);
        } else if (joint.parentId >= static_cast<int>(skeleton.joints.size())) {
            report.warnings << QStringLiteral("Joint %1 has invalid parent id %2.")
                                   .arg(joint.id)
                                   .arg(joint.parentId);
        } else {
            ++childReferenceCounts[static_cast<size_t>(joint.parentId)];
        }

        for (const int childId : joint.children) {
            if (childId < 0 || childId >= static_cast<int>(skeleton.joints.size())) {
                report.warnings << QStringLiteral("Joint %1 references invalid child id %2.")
                                       .arg(joint.id)
                                       .arg(childId);
                continue;
            }
            const auto& child = skeleton.joints[static_cast<size_t>(childId)];
            if (child.parentId != joint.id) {
                report.warnings << QStringLiteral("Joint %1 lists child %2, but that child has parent %3.")
                                       .arg(joint.id)
                                       .arg(childId)
                                       .arg(child.parentId);
            }
        }

        const auto& p = joint.globalPosition;
        minPoint.setX(std::min(minPoint.x(), p.x()));
        minPoint.setY(std::min(minPoint.y(), p.y()));
        minPoint.setZ(std::min(minPoint.z(), p.z()));
        maxPoint.setX(std::max(maxPoint.x(), p.x()));
        maxPoint.setY(std::max(maxPoint.y(), p.y()));
        maxPoint.setZ(std::max(maxPoint.z(), p.z()));
    }

    report.rootCount = static_cast<int>(report.rootJointIds.size());
    report.boundsMin = minPoint;
    report.boundsMax = maxPoint;
    report.boundsSize = maxPoint - minPoint;

    if (!bones.empty()) {
        report.shortestBoneLength = std::numeric_limits<float>::max();
        for (const auto& bone : bones) {
            if (!std::isfinite(bone.length)) {
                report.warnings << QStringLiteral("Bone %1 (%2 -> %3) has non-finite length.")
                                       .arg(bone.id)
                                       .arg(bone.parentJointId)
                                       .arg(bone.childJointId);
                continue;
            }
            if (bone.length == 0.0f) {
                report.warnings << QStringLiteral("Bone %1 (%2 -> %3) has zero length.")
                                       .arg(bone.id)
                                       .arg(bone.parentJointId)
                                       .arg(bone.childJointId);
            }
            report.shortestBoneLength = std::min(report.shortestBoneLength, bone.length);
            report.longestBoneLength = std::max(report.longestBoneLength, bone.length);
        }
        if (report.shortestBoneLength == std::numeric_limits<float>::max()) {
            report.shortestBoneLength = 0.0f;
        }
    }

    for (const auto& joint : skeleton.joints) {
        const bool hasChildren = joint.id >= 0 &&
            joint.id < static_cast<int>(childReferenceCounts.size()) &&
            childReferenceCounts[static_cast<size_t>(joint.id)] > 0;
        if (!hasChildren) {
            ++report.leafCount;
        }
    }

    if (report.rootCount == 0) {
        report.warnings << QStringLiteral("Skeleton has no root joint.");
    } else if (report.rootCount > 1) {
        report.warnings << QStringLiteral("Skeleton has multiple root joints: %1.")
                               .arg(idsToText(report.rootJointIds));
    }

    const int expectedBoneCount = report.jointCount - report.rootCount;
    if (report.boneCount != expectedBoneCount) {
        report.warnings << QStringLiteral("Bone count %1 does not match joints minus roots %2.")
                               .arg(report.boneCount)
                               .arg(expectedBoneCount);
    }

    for (const auto& [name, ids] : idsByName) {
        if (ids.size() > 1) {
            report.warnings << QStringLiteral("Duplicate joint name \"%1\" at ids: %2.")
                                   .arg(QString::fromStdString(name))
                                   .arg(idsToText(ids));
        }
    }

    for (size_t animationIndex = 0; animationIndex < skeleton.animations.size(); ++animationIndex) {
        const auto& animation = skeleton.animations[animationIndex];
        report.animationSummaries << QStringLiteral("%1: \"%2\", %3 channel(s), %4s")
                                         .arg(animationIndex)
                                         .arg(QString::fromStdString(animation.name))
                                         .arg(animation.channels.size())
                                         .arg(skeleton.animationDurationSeconds(animationIndex), 0, 'f', 3);
    }

    return report;
}
