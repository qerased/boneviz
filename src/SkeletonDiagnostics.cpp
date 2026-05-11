#include "SkeletonDiagnostics.h"

#include <QStringList>

#include <algorithm>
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
