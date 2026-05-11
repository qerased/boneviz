#include "NameHeuristicLabelingAlgorithm.h"

#include <QStringList>

namespace {
bool containsAny(const QString& text, const QStringList& needles)
{
    for (const auto& needle : needles) {
        if (text.contains(needle)) {
            return true;
        }
    }
    return false;
}

BoneCategory categoryFromName(const Joint& joint)
{
    const QString name = QString::fromStdString(joint.name).toLower();

    if (joint.parentId < 0) {
        return BoneCategory::Root;
    }
    if (containsAny(name, { QStringLiteral("head"), QStringLiteral("neck") })) {
        return BoneCategory::Head;
    }
    if (containsAny(name, { QStringLiteral("hair"), QStringLiteral("strand"), QStringLiteral("bang") })) {
        return BoneCategory::Hair;
    }
    if (containsAny(name, { QStringLiteral("wing"), QStringLiteral("feather") })) {
        return BoneCategory::Wing;
    }
    if (containsAny(name, { QStringLiteral("tail") })) {
        return BoneCategory::Tail;
    }
    if (containsAny(name, { QStringLiteral("hand"), QStringLiteral("finger"), QStringLiteral("thumb"), QStringLiteral("wrist") })) {
        return BoneCategory::Hand;
    }
    if (containsAny(name, { QStringLiteral("arm"), QStringLiteral("shoulder"), QStringLiteral("elbow"), QStringLiteral("clavicle") })) {
        return BoneCategory::Arm;
    }
    if (containsAny(name, { QStringLiteral("foot"), QStringLiteral("toe"), QStringLiteral("ankle") })) {
        return BoneCategory::Foot;
    }
    if (containsAny(name, { QStringLiteral("leg"), QStringLiteral("thigh"), QStringLiteral("knee"), QStringLiteral("calf"), QStringLiteral("hip") })) {
        return BoneCategory::Leg;
    }
    if (containsAny(name, { QStringLiteral("spine"), QStringLiteral("chest"), QStringLiteral("pelvis"), QStringLiteral("torso") })) {
        return BoneCategory::Spine;
    }

    return BoneCategory::Unknown;
}
}

QString NameHeuristicLabelingAlgorithm::id() const
{
    return QStringLiteral("name-heuristic");
}

QString NameHeuristicLabelingAlgorithm::name() const
{
    return QStringLiteral("Name Heuristic");
}

SkeletonLabeling NameHeuristicLabelingAlgorithm::label(const Skeleton& skeleton) const
{
    SkeletonLabeling labeling;
    labeling.categories.reserve(skeleton.joints.size());
    for (const auto& joint : skeleton.joints) {
        labeling.categories.push_back(categoryFromName(joint));
    }
    return labeling;
}
