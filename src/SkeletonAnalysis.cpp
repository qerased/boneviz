#include "SkeletonAnalysis.h"

#include <QQuaternion>

#include <functional>

namespace {
struct RestTransform {
    QVector3D position;
    QQuaternion rotation;
};
}

std::vector<QVector3D> SkeletonAnalysis::computeGlobalRestPositions(const Skeleton& skeleton)
{
    std::vector<RestTransform> transforms(skeleton.joints.size());
    std::vector<int> state(skeleton.joints.size(), 0);

    std::function<void(int)> computeJoint = [&](int jointId) {
        if (jointId < 0 || jointId >= static_cast<int>(skeleton.joints.size())) {
            return;
        }

        const size_t index = static_cast<size_t>(jointId);
        if (state[index] == 2) {
            return;
        }

        const auto& joint = skeleton.joints[index];
        if (state[index] == 1) {
            transforms[index].position = joint.restLocalPosition;
            transforms[index].rotation = joint.restLocalRotation.normalized();
            state[index] = 2;
            return;
        }

        state[index] = 1;
        if (joint.parentId >= 0 && joint.parentId < static_cast<int>(skeleton.joints.size())) {
            computeJoint(joint.parentId);
            const auto& parent = transforms[static_cast<size_t>(joint.parentId)];
            transforms[index].rotation = (parent.rotation * joint.restLocalRotation).normalized();
            transforms[index].position = parent.position + parent.rotation.rotatedVector(joint.restLocalPosition);
        } else {
            transforms[index].position = joint.restLocalPosition;
            transforms[index].rotation = joint.restLocalRotation.normalized();
        }
        state[index] = 2;
    };

    for (const auto& joint : skeleton.joints) {
        computeJoint(joint.id);
    }

    std::vector<QVector3D> positions;
    positions.reserve(transforms.size());
    for (const auto& transform : transforms) {
        positions.push_back(transform.position);
    }
    return positions;
}

std::vector<SkeletonAnalysisBone> SkeletonAnalysis::buildBones(const Skeleton& skeleton)
{
    const std::vector<QVector3D> restPositions = computeGlobalRestPositions(skeleton);

    std::vector<SkeletonAnalysisBone> bones;
    bones.reserve(skeleton.joints.size());

    for (const auto& joint : skeleton.joints) {
        if (joint.parentId < 0 || joint.parentId >= static_cast<int>(skeleton.joints.size())) {
            continue;
        }
        if (joint.id < 0 || joint.id >= static_cast<int>(restPositions.size())) {
            continue;
        }

        const QVector3D restVector = restPositions[static_cast<size_t>(joint.id)] -
            restPositions[static_cast<size_t>(joint.parentId)];
        const float length = restVector.length();

        SkeletonAnalysisBone bone;
        bone.id = static_cast<int>(bones.size());
        bone.parentJointId = joint.parentId;
        bone.childJointId = joint.id;
        bone.restVector = restVector;
        bone.length = length;
        if (length > 0.0f) {
            bone.restDirection = restVector / length;
        }

        bones.push_back(bone);
    }

    return bones;
}
