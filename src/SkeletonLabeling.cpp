#include "SkeletonLabeling.h"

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

BoneCategory SkeletonLabeling::categoryForJoint(int jointId) const
{
    if (jointId < 0 || jointId >= static_cast<int>(categories.size())) {
        return BoneCategory::Unknown;
    }
    return categories[static_cast<size_t>(jointId)];
}

QString boneCategoryName(BoneCategory category)
{
    switch (category) {
    case BoneCategory::Root:
        return QStringLiteral("Root");
    case BoneCategory::Spine:
        return QStringLiteral("Spine");
    case BoneCategory::Head:
        return QStringLiteral("Head");
    case BoneCategory::Arm:
        return QStringLiteral("Arm");
    case BoneCategory::Hand:
        return QStringLiteral("Hand");
    case BoneCategory::Leg:
        return QStringLiteral("Leg");
    case BoneCategory::Foot:
        return QStringLiteral("Foot");
    case BoneCategory::Wing:
        return QStringLiteral("Wing");
    case BoneCategory::Hair:
        return QStringLiteral("Hair");
    case BoneCategory::Tail:
        return QStringLiteral("Tail");
    case BoneCategory::Unknown:
    default:
        return QStringLiteral("Unknown");
    }
}

QString NoopLabelingAlgorithm::id() const
{
    return QStringLiteral("none");
}

QString NoopLabelingAlgorithm::name() const
{
    return QStringLiteral("No Labeling");
}

SkeletonLabeling NoopLabelingAlgorithm::label(const Skeleton& skeleton) const
{
    return { std::vector<BoneCategory>(skeleton.joints.size(), BoneCategory::Unknown) };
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

std::vector<std::unique_ptr<SkeletonLabelingAlgorithm>> SkeletonLabelingRegistry::createAlgorithms()
{
    std::vector<std::unique_ptr<SkeletonLabelingAlgorithm>> algorithms;
    algorithms.push_back(std::make_unique<NoopLabelingAlgorithm>());
    algorithms.push_back(std::make_unique<NameHeuristicLabelingAlgorithm>());
    return algorithms;
}
