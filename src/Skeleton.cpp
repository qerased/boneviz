#include "Skeleton.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>

namespace {
QVector3D sampleVectorKeyframes(const std::vector<VectorKeyframe>& keys, double time, const QVector3D& fallback)
{
    if (keys.empty()) {
        return fallback;
    }
    if (time <= keys.front().time) {
        return keys.front().value;
    }
    if (time >= keys.back().time) {
        return keys.back().value;
    }

    for (size_t i = 1; i < keys.size(); ++i) {
        if (time > keys[i].time) {
            continue;
        }

        const auto& previous = keys[i - 1];
        const auto& next = keys[i];
        const double span = std::max(next.time - previous.time, 0.000001);
        const float t = static_cast<float>((time - previous.time) / span);
        return previous.value * (1.0f - t) + next.value * t;
    }

    return keys.back().value;
}

QQuaternion sampleRotationKeyframes(const std::vector<RotationKeyframe>& keys, double time, const QQuaternion& fallback)
{
    if (keys.empty()) {
        return fallback;
    }
    if (time <= keys.front().time) {
        return keys.front().value.normalized();
    }
    if (time >= keys.back().time) {
        return keys.back().value.normalized();
    }

    for (size_t i = 1; i < keys.size(); ++i) {
        if (time > keys[i].time) {
            continue;
        }

        const auto& previous = keys[i - 1];
        const auto& next = keys[i];
        const double span = std::max(next.time - previous.time, 0.000001);
        const float t = static_cast<float>((time - previous.time) / span);
        return QQuaternion::slerp(previous.value, next.value, t).normalized();
    }

    return keys.back().value.normalized();
}
}

void Skeleton::clearDerivedData()
{
    for (auto& joint : joints) {
        joint.children.clear();
        joint.globalPosition = {};
        joint.globalRotation = {};
        joint.isLeaf = false;
    }
}

void Skeleton::computeChildren()
{
    for (auto& joint : joints) {
        joint.children.clear();
    }

    for (const auto& joint : joints) {
        if (joint.parentId >= 0 && joint.parentId < static_cast<int>(joints.size())) {
            joints[static_cast<size_t>(joint.parentId)].children.push_back(joint.id);
        }
    }
}

void Skeleton::computeGlobalTransforms()
{
    computeChildren();

    for (auto& joint : joints) {
        if (joint.parentId < 0 || joint.parentId >= static_cast<int>(joints.size())) {
            joint.globalPosition = joint.localPosition;
            joint.globalRotation = joint.localRotation.normalized();
            continue;
        }

        const auto& parent = joints[static_cast<size_t>(joint.parentId)];
        joint.globalRotation = (parent.globalRotation * joint.localRotation).normalized();
        joint.globalPosition = parent.globalPosition + parent.globalRotation.rotatedVector(joint.localPosition);
    }
}

void Skeleton::computeLeafFlags()
{
    computeChildren();

    for (auto& joint : joints) {
        joint.isLeaf = joint.children.empty();
    }
}

void Skeleton::resetPose()
{
    for (auto& joint : joints) {
        joint.localPosition = joint.restLocalPosition;
        joint.localRotation = joint.restLocalRotation;
    }
    computeGlobalTransforms();
    computeLeafFlags();
}

bool Skeleton::applyAnimation(size_t animationIndex, double timeInSeconds, AnimationTimeMode mode)
{
    if (animationIndex >= animations.size() || !std::isfinite(timeInSeconds)) {
        resetPose();
        return false;
    }

    resetPose();

    const auto& animation = animations[animationIndex];
    const double durationSeconds = animationDurationSeconds(animationIndex);
    double localTime = timeInSeconds * std::max(animation.ticksPerSecond, 0.000001);
    if (animation.duration > 0.0 && durationSeconds > 0.0) {
        const double seconds = mode == AnimationTimeMode::Loop
            ? std::fmod(std::max(timeInSeconds, 0.0), durationSeconds)
            : std::clamp(timeInSeconds, 0.0, durationSeconds);
        localTime = seconds * animation.ticksPerSecond;
    }

    for (const auto& channel : animation.channels) {
        if (channel.jointId < 0 || channel.jointId >= static_cast<int>(joints.size())) {
            continue;
        }

        auto& joint = joints[static_cast<size_t>(channel.jointId)];
        joint.localPosition = sampleVectorKeyframes(channel.positions, localTime, joint.localPosition);
        joint.localRotation = sampleRotationKeyframes(channel.rotations, localTime, joint.localRotation);
    }

    computeGlobalTransforms();
    computeLeafFlags();
    return true;
}

bool Skeleton::hasAnimations() const
{
    return !animations.empty();
}

double Skeleton::animationDurationSeconds(size_t animationIndex) const
{
    if (animationIndex >= animations.size()) {
        return 0.0;
    }

    const auto& animation = animations[animationIndex];
    if (animation.duration <= 0.0) {
        return 0.0;
    }

    return animation.duration / std::max(animation.ticksPerSecond, 0.000001);
}

std::vector<int> Skeleton::descendantIds(int jointId)
{
    if (jointId < 0 || jointId >= static_cast<int>(joints.size())) {
        return {};
    }

    computeChildren();

    std::vector<int> result;
    std::vector<int> stack = { jointId };
    while (!stack.empty()) {
        const int currentId = stack.back();
        stack.pop_back();

        if (currentId < 0 || currentId >= static_cast<int>(joints.size())) {
            continue;
        }

        result.push_back(currentId);
        const auto& children = joints[static_cast<size_t>(currentId)].children;
        stack.insert(stack.end(), children.begin(), children.end());
    }

    return result;
}

std::vector<int> Skeleton::jointIdsForRemoval(int jointId)
{
    if (jointId < 0 || jointId >= static_cast<int>(joints.size())) {
        return {};
    }

    computeChildren();

    const auto& joint = joints[static_cast<size_t>(jointId)];
    if (joint.parentId < 0 && joint.children.size() == 1) {
        return { jointId };
    }

    return descendantIds(jointId);
}

int Skeleton::removeJointSubtree(int jointId)
{
    if (jointId < 0 || jointId >= static_cast<int>(joints.size())) {
        return 0;
    }

    computeGlobalTransforms();

    const auto& jointToRemove = joints[static_cast<size_t>(jointId)];
    const bool promotesOnlyChild = jointToRemove.parentId < 0 && jointToRemove.children.size() == 1;
    const int promotedChildId = promotesOnlyChild ? jointToRemove.children.front() : -1;
    const QVector3D promotedLocalPosition = promotedChildId >= 0
        ? joints[static_cast<size_t>(promotedChildId)].globalPosition
        : QVector3D();
    const QQuaternion promotedLocalRotation = promotedChildId >= 0
        ? joints[static_cast<size_t>(promotedChildId)].globalRotation
        : QQuaternion();

    const std::vector<int> idsToRemove = jointIdsForRemoval(jointId);
    if (idsToRemove.empty()) {
        return 0;
    }

    std::unordered_set<int> removed(idsToRemove.begin(), idsToRemove.end());
    std::vector<int> oldToNew(joints.size(), -1);
    std::vector<Joint> kept;
    kept.reserve(joints.size() - idsToRemove.size());

    for (size_t i = 0; i < joints.size(); ++i) {
        if (removed.contains(static_cast<int>(i))) {
            continue;
        }

        oldToNew[i] = static_cast<int>(kept.size());
        kept.push_back(joints[i]);
    }

    for (auto& joint : kept) {
        joint.id = oldToNew[static_cast<size_t>(joint.id)];
        joint.parentId = joint.parentId >= 0 && joint.parentId < static_cast<int>(oldToNew.size())
            ? oldToNew[static_cast<size_t>(joint.parentId)]
            : -1;
    }

    if (promotedChildId >= 0) {
        const int promotedChildNewId = oldToNew[static_cast<size_t>(promotedChildId)];
        if (promotedChildNewId >= 0) {
            auto& promotedChild = kept[static_cast<size_t>(promotedChildNewId)];
            promotedChild.localPosition = promotedLocalPosition;
            promotedChild.localRotation = promotedLocalRotation;
            promotedChild.restLocalPosition = promotedLocalPosition;
            promotedChild.restLocalRotation = promotedLocalRotation;
        }
    }

    for (auto& animation : animations) {
        std::vector<JointAnimationChannel> keptChannels;
        keptChannels.reserve(animation.channels.size());
        for (auto channel : animation.channels) {
            if (channel.jointId < 0 || channel.jointId >= static_cast<int>(oldToNew.size())) {
                continue;
            }
            channel.jointId = oldToNew[static_cast<size_t>(channel.jointId)];
            if (channel.jointId >= 0) {
                keptChannels.push_back(std::move(channel));
            }
        }
        animation.channels = std::move(keptChannels);
    }

    joints = std::move(kept);
    computeGlobalTransforms();
    computeLeafFlags();
    return static_cast<int>(idsToRemove.size());
}

bool Skeleton::empty() const
{
    return joints.empty();
}

QVector3D Skeleton::center() const
{
    if (joints.empty()) {
        return {};
    }

    QVector3D minPoint(std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max());
    QVector3D maxPoint(std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest());

    for (const auto& joint : joints) {
        const auto& p = joint.globalPosition;
        minPoint.setX(std::min(minPoint.x(), p.x()));
        minPoint.setY(std::min(minPoint.y(), p.y()));
        minPoint.setZ(std::min(minPoint.z(), p.z()));
        maxPoint.setX(std::max(maxPoint.x(), p.x()));
        maxPoint.setY(std::max(maxPoint.y(), p.y()));
        maxPoint.setZ(std::max(maxPoint.z(), p.z()));
    }

    return (minPoint + maxPoint) * 0.5f;
}

float Skeleton::radius() const
{
    if (joints.empty()) {
        return 1.0f;
    }

    const QVector3D c = center();
    float result = 0.0f;
    for (const auto& joint : joints) {
        result = std::max(result, (joint.globalPosition - c).length());
    }

    return std::max(result, 0.1f);
}
