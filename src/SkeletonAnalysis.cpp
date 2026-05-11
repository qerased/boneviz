#include "SkeletonAnalysis.h"

#include <QQuaternion>

#include <algorithm>
#include <functional>
#include <limits>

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

std::vector<SkeletonAnalysisChain> SkeletonAnalysis::decomposeChains(const Skeleton& skeleton)
{
    const std::vector<SkeletonAnalysisBone> bones = buildBones(skeleton);
    const std::vector<QVector3D> restPositions = computeGlobalRestPositions(skeleton);

    std::vector<int> boneIdByChildJoint(skeleton.joints.size(), -1);
    for (const auto& bone : bones) {
        if (bone.childJointId >= 0 && bone.childJointId < static_cast<int>(boneIdByChildJoint.size())) {
            boneIdByChildJoint[static_cast<size_t>(bone.childJointId)] = bone.id;
        }
    }

    std::vector<int> distanceToRoot(skeleton.joints.size(), 0);
    std::function<int(int)> computeDistance = [&](int jointId) {
        if (jointId < 0 || jointId >= static_cast<int>(skeleton.joints.size())) {
            return 0;
        }

        const auto& joint = skeleton.joints[static_cast<size_t>(jointId)];
        if (joint.parentId < 0 || joint.parentId >= static_cast<int>(skeleton.joints.size())) {
            return 0;
        }
        return 1 + computeDistance(joint.parentId);
    };

    for (const auto& joint : skeleton.joints) {
        if (joint.id >= 0 && joint.id < static_cast<int>(distanceToRoot.size())) {
            distanceToRoot[static_cast<size_t>(joint.id)] = computeDistance(joint.id);
        }
    }

    std::function<int(int)> computeSubtreeSize = [&](int jointId) {
        if (jointId < 0 || jointId >= static_cast<int>(skeleton.joints.size())) {
            return 0;
        }

        int result = 1;
        const auto& joint = skeleton.joints[static_cast<size_t>(jointId)];
        for (const int childId : joint.children) {
            result += computeSubtreeSize(childId);
        }
        return result;
    };

    auto degree = [&](const Joint& joint) {
        return static_cast<int>(joint.children.size()) + (joint.parentId >= 0 ? 1 : 0);
    };

    std::vector<SkeletonAnalysisChain> chains;

    for (const auto& startJoint : skeleton.joints) {
        if (startJoint.children.empty()) {
            continue;
        }

        const bool isChainStart = startJoint.parentId < 0 || degree(startJoint) != 2;
        if (!isChainStart) {
            continue;
        }

        for (const int firstChildId : startJoint.children) {
            if (firstChildId < 0 || firstChildId >= static_cast<int>(skeleton.joints.size())) {
                continue;
            }

            SkeletonAnalysisChain chain;
            chain.id = static_cast<int>(chains.size());
            chain.startJointId = startJoint.id;
            chain.jointIds.push_back(startJoint.id);

            int currentId = firstChildId;
            while (currentId >= 0 && currentId < static_cast<int>(skeleton.joints.size())) {
                const auto& current = skeleton.joints[static_cast<size_t>(currentId)];
                chain.jointIds.push_back(currentId);

                if (currentId < static_cast<int>(boneIdByChildJoint.size())) {
                    const int boneId = boneIdByChildJoint[static_cast<size_t>(currentId)];
                    if (boneId >= 0) {
                        chain.boneIds.push_back(boneId);
                        chain.length += bones[static_cast<size_t>(boneId)].length;
                    }
                }

                if (current.children.empty() || degree(current) != 2) {
                    break;
                }

                currentId = current.children.front();
            }

            if (chain.boneIds.empty()) {
                continue;
            }

            chain.endJointId = chain.jointIds.back();
            chain.boneCount = static_cast<int>(chain.boneIds.size());
            chain.isTerminal = skeleton.joints[static_cast<size_t>(chain.endJointId)].children.empty();
            chain.subtreeSize = computeSubtreeSize(chain.endJointId);
            chain.distanceToRoot = chain.startJointId >= 0 &&
                    chain.startJointId < static_cast<int>(distanceToRoot.size())
                ? distanceToRoot[static_cast<size_t>(chain.startJointId)]
                : 0;

            QVector3D minPoint(std::numeric_limits<float>::max(),
                               std::numeric_limits<float>::max(),
                               std::numeric_limits<float>::max());
            QVector3D maxPoint(std::numeric_limits<float>::lowest(),
                               std::numeric_limits<float>::lowest(),
                               std::numeric_limits<float>::lowest());
            for (const int jointId : chain.jointIds) {
                if (jointId < 0 || jointId >= static_cast<int>(restPositions.size())) {
                    continue;
                }
                const auto& p = restPositions[static_cast<size_t>(jointId)];
                minPoint.setX(std::min(minPoint.x(), p.x()));
                minPoint.setY(std::min(minPoint.y(), p.y()));
                minPoint.setZ(std::min(minPoint.z(), p.z()));
                maxPoint.setX(std::max(maxPoint.x(), p.x()));
                maxPoint.setY(std::max(maxPoint.y(), p.y()));
                maxPoint.setZ(std::max(maxPoint.z(), p.z()));
            }

            chain.boundsMin = minPoint;
            chain.boundsMax = maxPoint;

            if (chain.startJointId >= 0 &&
                chain.startJointId < static_cast<int>(restPositions.size()) &&
                chain.endJointId >= 0 &&
                chain.endJointId < static_cast<int>(restPositions.size())) {
                const QVector3D direction = restPositions[static_cast<size_t>(chain.endJointId)] -
                    restPositions[static_cast<size_t>(chain.startJointId)];
                if (direction.length() > 0.0f) {
                    chain.meanDirection = direction.normalized();
                }
            }

            chains.push_back(chain);
        }
    }

    float maxLength = 0.0f;
    int maxDistanceToRoot = 0;
    for (const auto& chain : chains) {
        maxLength = std::max(maxLength, chain.length);
        maxDistanceToRoot = std::max(maxDistanceToRoot, chain.distanceToRoot);
    }

    float maxCenterlineScore = 0.0f;
    for (auto& chain : chains) {
        const float subtreeScore = skeleton.joints.empty()
            ? 0.0f
            : static_cast<float>(chain.subtreeSize) / static_cast<float>(skeleton.joints.size());
        const float lengthScore = maxLength > 0.0f ? chain.length / maxLength : 0.0f;
        const float rootProximityScore = maxDistanceToRoot > 0
            ? 1.0f - static_cast<float>(chain.distanceToRoot) / static_cast<float>(maxDistanceToRoot)
            : 1.0f;

        float branchScore = 0.0f;
        if (chain.startJointId >= 0 && chain.startJointId < static_cast<int>(skeleton.joints.size())) {
            branchScore = std::max(branchScore,
                                   skeleton.joints[static_cast<size_t>(chain.startJointId)].children.size() > 1 ? 1.0f : 0.0f);
        }
        if (chain.endJointId >= 0 && chain.endJointId < static_cast<int>(skeleton.joints.size())) {
            branchScore = std::max(branchScore,
                                   skeleton.joints[static_cast<size_t>(chain.endJointId)].children.empty() ? 0.0f : 1.0f);
        }

        const float terminalPenalty = chain.isTerminal ? 0.70f : 1.0f;
        chain.centerlineScore = terminalPenalty *
            (0.50f * subtreeScore +
             0.25f * lengthScore +
             0.20f * rootProximityScore +
             0.05f * branchScore);
        maxCenterlineScore = std::max(maxCenterlineScore, chain.centerlineScore);
    }

    for (auto& chain : chains) {
        chain.isCenterlineCandidate = maxCenterlineScore >= 0.25f &&
            chain.centerlineScore >= maxCenterlineScore * 0.70f;
    }

    return chains;
}
