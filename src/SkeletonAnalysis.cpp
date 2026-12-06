#include "SkeletonAnalysis.h"

#include "SkeletonAnalysisConfig.h"

#include <QQuaternion>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <numeric>
#include <utility>

namespace {
struct RestTransform {
    QVector3D position;
    QQuaternion rotation;
};

float signedPlaneDistance(const QVector3D& point, const QVector3D& normal, float offset)
{
    return QVector3D::dotProduct(point, normal) - offset;
}

QVector3D mirroredPoint(const QVector3D& point, const QVector3D& normal, float offset)
{
    return point - normal * (2.0f * signedPlaneDistance(point, normal, offset));
}

float nearestPointDistance(const QVector3D& point, const std::vector<QVector3D>& points)
{
    float bestDistance = std::numeric_limits<float>::max();
    for (const auto& candidate : points) {
        bestDistance = std::min(bestDistance, (point - candidate).length());
    }
    return bestDistance == std::numeric_limits<float>::max() ? 0.0f : bestDistance;
}

SkeletonSide sideFromDistance(float distance, float centerEpsilon, bool hasReliablePlane)
{
    if (!hasReliablePlane) {
        return SkeletonSide::Unknown;
    }
    if (std::abs(distance) <= centerEpsilon) {
        return SkeletonSide::Center;
    }
    return distance > 0.0f ? SkeletonSide::Right : SkeletonSide::Left;
}

bool areOppositeSides(SkeletonSide a, SkeletonSide b)
{
    return (a == SkeletonSide::Left && b == SkeletonSide::Right) ||
        (a == SkeletonSide::Right && b == SkeletonSide::Left);
}

float ratioSimilarity(float a, float b)
{
    const float denominator = std::max(std::max(a, b), 0.000001f);
    return std::clamp(1.0f - std::abs(a - b) / denominator, 0.0f, 1.0f);
}

float boolSimilarity(bool a, bool b)
{
    return a == b ? 1.0f : 0.0f;
}

QVector3D restPositionForJoint(const std::vector<QVector3D>& restPositions, int jointId)
{
    if (jointId < 0 || jointId >= static_cast<int>(restPositions.size())) {
        return {};
    }
    return restPositions[static_cast<size_t>(jointId)];
}

float mirroredEndpointSimilarity(const SkeletonAnalysisChain& a,
                                 const SkeletonAnalysisChain& b,
                                 const std::vector<QVector3D>& restPositions,
                                 const SkeletonSymmetryResult& symmetry,
                                 float diagonal)
{
    const QVector3D mirroredStart = mirroredPoint(restPositionForJoint(restPositions, a.startJointId),
                                                  symmetry.planeNormal,
                                                  symmetry.planeOffset);
    const QVector3D mirroredEnd = mirroredPoint(restPositionForJoint(restPositions, a.endJointId),
                                                symmetry.planeNormal,
                                                symmetry.planeOffset);
    const float startError = (mirroredStart - restPositionForJoint(restPositions, b.startJointId)).length();
    const float endError = (mirroredEnd - restPositionForJoint(restPositions, b.endJointId)).length();
    const float normalizedError = (startError + endError) * 0.5f / std::max(diagonal, 0.000001f);
    return std::clamp(1.0f - normalizedError * 5.0f, 0.0f, 1.0f);
}

ChainStaticRole topStaticRole(const ChainStaticRoleScores& scores,
                              float* confidence,
                              ChainStaticRole* secondRole,
                              float* secondConfidence)
{
    const std::array<std::pair<ChainStaticRole, float>, 8> values = {
        std::pair { ChainStaticRole::Centerline, scores.centerline },
        std::pair { ChainStaticRole::Appendage, scores.appendage },
        std::pair { ChainStaticRole::TerminalEffector, scores.terminalEffector },
        std::pair { ChainStaticRole::DigitGroup, scores.digitGroup },
        std::pair { ChainStaticRole::HeadCandidate, scores.headCandidate },
        std::pair { ChainStaticRole::TailCandidate, scores.tailCandidate },
        std::pair { ChainStaticRole::Accessory, scores.accessory },
        std::pair { ChainStaticRole::Unknown, scores.unknown },
    };

    auto best = values[0];
    auto second = values[1];
    if (second.second > best.second) {
        std::swap(best, second);
    }
    for (size_t i = 2; i < values.size(); ++i) {
        const auto& value = values[i];
        if (value.second > best.second) {
            second = best;
            best = value;
        } else if (value.second > second.second) {
            second = value;
        }
    }
    if (confidence) {
        *confidence = best.second;
    }
    if (secondRole) {
        *secondRole = second.first;
    }
    if (secondConfidence) {
        *secondConfidence = second.second;
    }
    return best.first;
}

ChainStaticRoleScores normalizedStaticScores(float centerline,
                                             float appendage,
                                             float terminalEffector,
                                             float digitGroup,
                                             float headCandidate,
                                             float tailCandidate,
                                             float accessory)
{
    ChainStaticRoleScores scores;
    scores.centerline = std::max(centerline, 0.0f);
    scores.appendage = std::max(appendage, 0.0f);
    scores.terminalEffector = std::max(terminalEffector, 0.0f);
    scores.digitGroup = std::max(digitGroup, 0.0f);
    scores.headCandidate = std::max(headCandidate, 0.0f);
    scores.tailCandidate = std::max(tailCandidate, 0.0f);
    scores.accessory = std::max(accessory, 0.0f);

    const float bestKnown = std::max({ scores.centerline,
                                       scores.appendage,
                                       scores.terminalEffector,
                                       scores.digitGroup,
                                       scores.headCandidate,
                                       scores.tailCandidate,
                                       scores.accessory });
    scores.unknown = std::clamp(0.45f - bestKnown * 0.35f, 0.05f, 0.45f);

    const float sum = scores.centerline +
        scores.appendage +
        scores.terminalEffector +
        scores.digitGroup +
        scores.headCandidate +
        scores.tailCandidate +
        scores.accessory +
        scores.unknown;
    if (sum <= 0.0f) {
        return scores;
    }

    scores.centerline /= sum;
    scores.appendage /= sum;
    scores.terminalEffector /= sum;
    scores.digitGroup /= sum;
    scores.headCandidate /= sum;
    scores.tailCandidate /= sum;
    scores.accessory /= sum;
    scores.unknown /= sum;
    return scores;
}

ChainMotionRole topMotionRole(const ChainMotionRoleScores& scores,
                              float* confidence,
                              ChainMotionRole* secondRole,
                              float* secondConfidence)
{
    const std::array<std::pair<ChainMotionRole, float>, 8> values = {
        std::pair { ChainMotionRole::SupportLimb, scores.supportLimb },
        std::pair { ChainMotionRole::Manipulator, scores.manipulator },
        std::pair { ChainMotionRole::Propulsor, scores.propulsor },
        std::pair { ChainMotionRole::BalanceTail, scores.balanceTail },
        std::pair { ChainMotionRole::SensorHead, scores.sensorHead },
        std::pair { ChainMotionRole::PassiveSecondary, scores.passiveSecondary },
        std::pair { ChainMotionRole::ControlHelper, scores.controlHelper },
        std::pair { ChainMotionRole::Unknown, scores.unknown },
    };

    auto best = values[0];
    auto second = values[1];
    if (second.second > best.second) {
        std::swap(best, second);
    }
    for (size_t i = 2; i < values.size(); ++i) {
        const auto& value = values[i];
        if (value.second > best.second) {
            second = best;
            best = value;
        } else if (value.second > second.second) {
            second = value;
        }
    }

    if (confidence) {
        *confidence = best.second;
    }
    if (secondRole) {
        *secondRole = second.first;
    }
    if (secondConfidence) {
        *secondConfidence = second.second;
    }
    return best.first;
}

ChainMotionRoleScores normalizedMotionScores(float supportLimb,
                                             float manipulator,
                                             float propulsor,
                                             float balanceTail,
                                             float sensorHead,
                                             float passiveSecondary,
                                             float controlHelper,
                                             bool hasMotion)
{
    ChainMotionRoleScores scores;
    if (!hasMotion) {
        return scores;
    }

    scores.supportLimb = std::max(supportLimb, 0.0f);
    scores.manipulator = std::max(manipulator, 0.0f);
    scores.propulsor = std::max(propulsor, 0.0f);
    scores.balanceTail = std::max(balanceTail, 0.0f);
    scores.sensorHead = std::max(sensorHead, 0.0f);
    scores.passiveSecondary = std::max(passiveSecondary, 0.0f);
    scores.controlHelper = std::max(controlHelper, 0.0f);

    const float bestKnown = std::max({ scores.supportLimb,
                                       scores.manipulator,
                                       scores.propulsor,
                                       scores.balanceTail,
                                       scores.sensorHead,
                                       scores.passiveSecondary,
                                       scores.controlHelper });
    scores.unknown = std::clamp(0.50f - bestKnown * 0.35f, 0.05f, 0.50f);

    const float sum = scores.supportLimb +
        scores.manipulator +
        scores.propulsor +
        scores.balanceTail +
        scores.sensorHead +
        scores.passiveSecondary +
        scores.controlHelper +
        scores.unknown;
    if (sum <= 0.0f) {
        return scores;
    }

    scores.supportLimb /= sum;
    scores.manipulator /= sum;
    scores.propulsor /= sum;
    scores.balanceTail /= sum;
    scores.sensorHead /= sum;
    scores.passiveSecondary /= sum;
    scores.controlHelper /= sum;
    scores.unknown /= sum;
    return scores;
}

ChainFinalRole topFinalRole(const ChainFinalRoleScores& scores,
                            float* confidence,
                            ChainFinalRole* secondRole,
                            float* secondConfidence)
{
    const std::array<std::pair<ChainFinalRole, float>, 11> values = {
        std::pair { ChainFinalRole::Centerline, scores.centerline },
        std::pair { ChainFinalRole::SupportLimb, scores.supportLimb },
        std::pair { ChainFinalRole::Manipulator, scores.manipulator },
        std::pair { ChainFinalRole::Propulsor, scores.propulsor },
        std::pair { ChainFinalRole::BalanceTail, scores.balanceTail },
        std::pair { ChainFinalRole::SensorHead, scores.sensorHead },
        std::pair { ChainFinalRole::PassiveSecondary, scores.passiveSecondary },
        std::pair { ChainFinalRole::ControlHelper, scores.controlHelper },
        std::pair { ChainFinalRole::TerminalEffector, scores.terminalEffector },
        std::pair { ChainFinalRole::Accessory, scores.accessory },
        std::pair { ChainFinalRole::Unknown, scores.unknown },
    };

    auto best = values[0];
    auto second = values[1];
    if (second.second > best.second) {
        std::swap(best, second);
    }
    for (size_t i = 2; i < values.size(); ++i) {
        const auto& value = values[i];
        if (value.second > best.second) {
            second = best;
            best = value;
        } else if (value.second > second.second) {
            second = value;
        }
    }

    if (confidence) {
        *confidence = best.second;
    }
    if (secondRole) {
        *secondRole = second.first;
    }
    if (secondConfidence) {
        *secondConfidence = second.second;
    }
    return best.first;
}

ChainFinalRoleScores normalizedFinalScores(float centerline,
                                           float supportLimb,
                                           float manipulator,
                                           float propulsor,
                                           float balanceTail,
                                           float sensorHead,
                                           float passiveSecondary,
                                           float controlHelper,
                                           float terminalEffector,
                                           float accessory,
                                           float conflict)
{
    ChainFinalRoleScores scores;
    const float conflictPenalty = std::clamp(1.0f - conflict * 0.35f, 0.35f, 1.0f);
    scores.centerline = std::max(centerline, 0.0f) * conflictPenalty;
    scores.supportLimb = std::max(supportLimb, 0.0f) * conflictPenalty;
    scores.manipulator = std::max(manipulator, 0.0f) * conflictPenalty;
    scores.propulsor = std::max(propulsor, 0.0f) * conflictPenalty;
    scores.balanceTail = std::max(balanceTail, 0.0f) * conflictPenalty;
    scores.sensorHead = std::max(sensorHead, 0.0f) * conflictPenalty;
    scores.passiveSecondary = std::max(passiveSecondary, 0.0f) * conflictPenalty;
    scores.controlHelper = std::max(controlHelper, 0.0f) * conflictPenalty;
    scores.terminalEffector = std::max(terminalEffector, 0.0f) * conflictPenalty;
    scores.accessory = std::max(accessory, 0.0f) * conflictPenalty;

    const float bestKnown = std::max({ scores.centerline,
                                       scores.supportLimb,
                                       scores.manipulator,
                                       scores.propulsor,
                                       scores.balanceTail,
                                       scores.sensorHead,
                                       scores.passiveSecondary,
                                       scores.controlHelper,
                                       scores.terminalEffector,
                                       scores.accessory });
    scores.unknown = std::clamp(0.45f - bestKnown * 0.25f + conflict * 0.20f, 0.05f, 0.65f);

    const float sum = scores.centerline +
        scores.supportLimb +
        scores.manipulator +
        scores.propulsor +
        scores.balanceTail +
        scores.sensorHead +
        scores.passiveSecondary +
        scores.controlHelper +
        scores.terminalEffector +
        scores.accessory +
        scores.unknown;
    if (sum <= 0.0f) {
        return scores;
    }

    scores.centerline /= sum;
    scores.supportLimb /= sum;
    scores.manipulator /= sum;
    scores.propulsor /= sum;
    scores.balanceTail /= sum;
    scores.sensorHead /= sum;
    scores.passiveSecondary /= sum;
    scores.controlHelper /= sum;
    scores.terminalEffector /= sum;
    scores.accessory /= sum;
    scores.unknown /= sum;
    return scores;
}
}

const char* skeletonSideName(SkeletonSide side)
{
    switch (side) {
    case SkeletonSide::Left:
        return "left";
    case SkeletonSide::Right:
        return "right";
    case SkeletonSide::Center:
        return "center";
    case SkeletonSide::Unknown:
    default:
        return "unknown";
    }
}

const char* chainStaticRoleName(ChainStaticRole role)
{
    switch (role) {
    case ChainStaticRole::Centerline:
        return "centerline";
    case ChainStaticRole::Appendage:
        return "appendage";
    case ChainStaticRole::TerminalEffector:
        return "terminal_effector";
    case ChainStaticRole::DigitGroup:
        return "digit_group";
    case ChainStaticRole::HeadCandidate:
        return "head_candidate";
    case ChainStaticRole::TailCandidate:
        return "tail_candidate";
    case ChainStaticRole::Accessory:
        return "accessory";
    case ChainStaticRole::Unknown:
    default:
        return "unknown";
    }
}

const char* chainMotionRoleName(ChainMotionRole role)
{
    switch (role) {
    case ChainMotionRole::SupportLimb:
        return "support_limb";
    case ChainMotionRole::Manipulator:
        return "manipulator";
    case ChainMotionRole::Propulsor:
        return "propulsor";
    case ChainMotionRole::BalanceTail:
        return "balance_tail";
    case ChainMotionRole::SensorHead:
        return "sensor_head";
    case ChainMotionRole::PassiveSecondary:
        return "passive_secondary";
    case ChainMotionRole::ControlHelper:
        return "control_helper";
    case ChainMotionRole::Unknown:
    default:
        return "unknown";
    }
}

const char* chainFinalRoleName(ChainFinalRole role)
{
    switch (role) {
    case ChainFinalRole::Centerline:
        return "centerline";
    case ChainFinalRole::SupportLimb:
        return "support_limb";
    case ChainFinalRole::Manipulator:
        return "manipulator";
    case ChainFinalRole::Propulsor:
        return "propulsor";
    case ChainFinalRole::BalanceTail:
        return "balance_tail";
    case ChainFinalRole::SensorHead:
        return "sensor_head";
    case ChainFinalRole::PassiveSecondary:
        return "passive_secondary";
    case ChainFinalRole::ControlHelper:
        return "control_helper";
    case ChainFinalRole::TerminalEffector:
        return "terminal_effector";
    case ChainFinalRole::Accessory:
        return "accessory";
    case ChainFinalRole::Unknown:
    default:
        return "unknown";
    }
}

SkeletonAnalysisResult SkeletonAnalysis::analyze(const Skeleton& skeleton)
{
    SkeletonAnalysisResult result;
    result.bones = buildBones(skeleton);
    result.chains = decomposeChains(skeleton);
    result.symmetry = estimateSymmetry(skeleton, result.chains);
    return result;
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

        const float terminalPenalty = chain.isTerminal ? SkeletonAnalysisConfig::centerlineTerminalPenalty : 1.0f;
        chain.centerlineScore = terminalPenalty *
            (0.50f * subtreeScore +
             0.25f * lengthScore +
             0.20f * rootProximityScore +
             0.05f * branchScore);
        maxCenterlineScore = std::max(maxCenterlineScore, chain.centerlineScore);
    }

    for (auto& chain : chains) {
        chain.isCenterlineCandidate = maxCenterlineScore >= SkeletonAnalysisConfig::centerlineMinScore &&
            chain.centerlineScore >= maxCenterlineScore * SkeletonAnalysisConfig::centerlineCandidateRatio;
    }

    const SkeletonSymmetryResult symmetry = estimateSymmetry(skeleton, chains);
    for (auto& chain : chains) {
        if (chain.id >= 0 && chain.id < static_cast<int>(symmetry.chainSides.size())) {
            chain.side = symmetry.chainSides[static_cast<size_t>(chain.id)];
        }
    }

    QVector3D minPoint(std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max());
    QVector3D maxPoint(std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest());
    for (const auto& point : restPositions) {
        minPoint.setX(std::min(minPoint.x(), point.x()));
        minPoint.setY(std::min(minPoint.y(), point.y()));
        minPoint.setZ(std::min(minPoint.z(), point.z()));
        maxPoint.setX(std::max(maxPoint.x(), point.x()));
        maxPoint.setY(std::max(maxPoint.y(), point.y()));
        maxPoint.setZ(std::max(maxPoint.z(), point.z()));
    }
    const float diagonal = std::max((maxPoint - minPoint).length(), 0.000001f);

    int nextPairId = 0;
    for (size_t i = 0; i < chains.size(); ++i) {
        if (chains[i].pairId >= 0 || symmetry.confidence < SkeletonAnalysisConfig::reliableSymmetryConfidence) {
            continue;
        }

        int bestIndex = -1;
        float bestScore = 0.0f;
        for (size_t j = i + 1; j < chains.size(); ++j) {
            if (chains[j].pairId >= 0 || !areOppositeSides(chains[i].side, chains[j].side)) {
                continue;
            }

            const float lengthScore = ratioSimilarity(chains[i].length, chains[j].length);
            const float boneCountScore = ratioSimilarity(static_cast<float>(chains[i].boneCount), static_cast<float>(chains[j].boneCount));
            const float rootDistanceScore = ratioSimilarity(static_cast<float>(chains[i].distanceToRoot + 1),
                                                            static_cast<float>(chains[j].distanceToRoot + 1));
            const float terminalScore = boolSimilarity(chains[i].isTerminal, chains[j].isTerminal);
            const float mirrorScore = mirroredEndpointSimilarity(chains[i], chains[j], restPositions, symmetry, diagonal);

            const float score = 0.35f * mirrorScore +
                0.25f * lengthScore +
                0.15f * boneCountScore +
                0.15f * rootDistanceScore +
                0.10f * terminalScore;
            if (score > bestScore) {
                bestScore = score;
                bestIndex = static_cast<int>(j);
            }
        }

        if (bestIndex >= 0 && bestScore >= SkeletonAnalysisConfig::pairMinConfidence) {
            chains[i].pairId = nextPairId;
            chains[static_cast<size_t>(bestIndex)].pairId = nextPairId;
            chains[i].pairConfidence = bestScore;
            chains[static_cast<size_t>(bestIndex)].pairConfidence = bestScore;
            ++nextPairId;
        }
    }

    for (auto& chain : chains) {
        const float pairedScore = chain.pairId >= 0 ? chain.pairConfidence : 0.0f;
        const float sideScore = chain.side == SkeletonSide::Left || chain.side == SkeletonSide::Right ? 1.0f : 0.0f;
        const float centerSideScore = chain.side == SkeletonSide::Center ? 1.0f : 0.0f;
        const float terminalScore = chain.isTerminal ? 1.0f : 0.0f;
        const float shortSubtreeScore = chain.subtreeSize <= 2 ? 1.0f : 0.0f;
        const float shortLengthScore = maxLength > 0.0f ? std::clamp(1.0f - chain.length / maxLength, 0.0f, 1.0f) : 0.0f;
        const float distalScore = maxDistanceToRoot > 0
            ? std::clamp(static_cast<float>(chain.distanceToRoot) / static_cast<float>(maxDistanceToRoot), 0.0f, 1.0f)
            : 0.0f;
        const float centerlineEvidence = chain.centerlineScore;

        const float centerline = centerlineEvidence * (0.75f + 0.25f * centerSideScore);
        const float appendage = 0.40f * pairedScore +
            0.25f * sideScore +
            0.20f * terminalScore +
            0.15f * (1.0f - std::clamp(centerlineEvidence, 0.0f, 1.0f));
        const float terminalEffector = terminalScore * (0.45f + 0.30f * distalScore + 0.25f * pairedScore);
        const float digitGroup = terminalScore * shortSubtreeScore * shortLengthScore * (0.35f + 0.65f * sideScore);
        const float headCandidate = terminalScore * centerSideScore * centerlineEvidence * 0.90f;
        const float tailCandidate = terminalScore * centerSideScore * ratioSimilarity(chain.length, maxLength) * 0.75f;
        const float accessory = shortSubtreeScore * shortLengthScore * (0.40f + 0.25f * terminalScore) *
            (1.0f - std::min(pairedScore, 0.8f));

        chain.staticRoleScores = normalizedStaticScores(centerline,
                                                        appendage,
                                                        terminalEffector,
                                                        digitGroup,
                                                        headCandidate,
                                                        tailCandidate,
                                                        accessory);
        chain.staticTopRole = topStaticRole(chain.staticRoleScores,
                                            &chain.staticConfidence,
                                            &chain.staticSecondRole,
                                            &chain.staticSecondConfidence);
    }

    return chains;
}

SkeletonSymmetryResult SkeletonAnalysis::estimateSymmetry(const Skeleton& skeleton, const std::vector<SkeletonAnalysisChain>& chains)
{
    SkeletonSymmetryResult result;
    result.jointSides.assign(skeleton.joints.size(), SkeletonSide::Unknown);
    result.chainSides.assign(chains.size(), SkeletonSide::Unknown);

    const std::vector<QVector3D> restPositions = computeGlobalRestPositions(skeleton);
    if (restPositions.size() < 2) {
        return result;
    }

    QVector3D minPoint(std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max(),
                       std::numeric_limits<float>::max());
    QVector3D maxPoint(std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest(),
                       std::numeric_limits<float>::lowest());
    for (const auto& point : restPositions) {
        minPoint.setX(std::min(minPoint.x(), point.x()));
        minPoint.setY(std::min(minPoint.y(), point.y()));
        minPoint.setZ(std::min(minPoint.z(), point.z()));
        maxPoint.setX(std::max(maxPoint.x(), point.x()));
        maxPoint.setY(std::max(maxPoint.y(), point.y()));
        maxPoint.setZ(std::max(maxPoint.z(), point.z()));
    }

    const QVector3D center = (minPoint + maxPoint) * 0.5f;
    const float diagonal = std::max((maxPoint - minPoint).length(), 0.000001f);
    const std::array<QVector3D, 3> normals = {
        QVector3D(1.0f, 0.0f, 0.0f),
        QVector3D(0.0f, 1.0f, 0.0f),
        QVector3D(0.0f, 0.0f, 1.0f),
    };

    float bestError = std::numeric_limits<float>::max();
    QVector3D bestNormal = normals.front();
    float bestOffset = 0.0f;

    for (const auto& normal : normals) {
        const float offset = QVector3D::dotProduct(center, normal);
        float errorSum = 0.0f;
        for (const auto& point : restPositions) {
            errorSum += nearestPointDistance(mirroredPoint(point, normal, offset), restPositions);
        }

        const float normalizedError = errorSum / static_cast<float>(restPositions.size()) / diagonal;
        if (normalizedError < bestError) {
            bestError = normalizedError;
            bestNormal = normal;
            bestOffset = offset;
        }
    }

    result.planeNormal = bestNormal;
    result.planeOffset = bestOffset;
    result.mirrorError = bestError;
    result.confidence = std::clamp(1.0f - bestError * 4.0f, 0.0f, 1.0f);

    const bool hasReliablePlane = result.confidence >= SkeletonAnalysisConfig::reliableSymmetryConfidence;
    const float centerEpsilon = diagonal * SkeletonAnalysisConfig::symmetryCenterEpsilonDiagonalFactor;
    for (const auto& joint : skeleton.joints) {
        if (joint.id < 0 || joint.id >= static_cast<int>(restPositions.size())) {
            continue;
        }
        const float distance = signedPlaneDistance(restPositions[static_cast<size_t>(joint.id)], bestNormal, bestOffset);
        result.jointSides[static_cast<size_t>(joint.id)] = sideFromDistance(distance, centerEpsilon, hasReliablePlane);
    }

    for (const auto& chain : chains) {
        if (chain.id < 0 || chain.id >= static_cast<int>(result.chainSides.size()) || chain.jointIds.empty()) {
            continue;
        }

        float distanceSum = 0.0f;
        int distanceCount = 0;
        for (const int jointId : chain.jointIds) {
            if (jointId < 0 || jointId >= static_cast<int>(restPositions.size())) {
                continue;
            }
            distanceSum += signedPlaneDistance(restPositions[static_cast<size_t>(jointId)], bestNormal, bestOffset);
            ++distanceCount;
        }

        const float averageDistance = distanceCount > 0 ? distanceSum / static_cast<float>(distanceCount) : 0.0f;
        result.chainSides[static_cast<size_t>(chain.id)] = sideFromDistance(averageDistance, centerEpsilon, hasReliablePlane);
    }

    return result;
}

SkeletonMotionAnalysis SkeletonAnalysis::sampleMotion(const Skeleton& skeleton, size_t animationIndex, int sampleCount)
{
    SkeletonMotionAnalysis analysis;
    analysis.animationIndex = animationIndex;

    if (animationIndex >= skeleton.animations.size()) {
        return analysis;
    }

    analysis.durationSeconds = skeleton.animationDurationSeconds(animationIndex);
    if (analysis.durationSeconds <= 0.0 || skeleton.joints.empty()) {
        return analysis;
    }

    analysis.hasAnimation = true;
    analysis.sampleCount = std::max(sampleCount, 2);
    analysis.frames.reserve(static_cast<size_t>(analysis.sampleCount));

    Skeleton sampledSkeleton = skeleton;
    for (int frameIndex = 0; frameIndex < analysis.sampleCount; ++frameIndex) {
        const double t = analysis.sampleCount > 1
            ? analysis.durationSeconds * static_cast<double>(frameIndex) / static_cast<double>(analysis.sampleCount - 1)
            : 0.0;
        sampledSkeleton.applyAnimation(animationIndex, t, AnimationTimeMode::Clamp);

        SkeletonMotionFrame frame;
        frame.timeSeconds = t;
        frame.globalJointPositions.reserve(sampledSkeleton.joints.size());
        frame.globalJointRotations.reserve(sampledSkeleton.joints.size());
        frame.rootRelativeJointPositions.reserve(sampledSkeleton.joints.size());

        const auto& root = sampledSkeleton.joints.front();
        const QVector3D rootPosition = root.globalPosition;
        const QQuaternion inverseRootRotation = root.globalRotation.conjugated().normalized();

        for (const auto& joint : sampledSkeleton.joints) {
            frame.globalJointPositions.push_back(joint.globalPosition);
            frame.globalJointRotations.push_back(joint.globalRotation);
            frame.rootRelativeJointPositions.push_back(inverseRootRotation.rotatedVector(joint.globalPosition - rootPosition));
        }

        analysis.frames.push_back(std::move(frame));
    }

    if (analysis.frames.size() >= 2) {
        analysis.rootDisplacement = (analysis.frames.back().globalJointPositions.front() -
                                     analysis.frames.front().globalJointPositions.front()).length();
    }

    for (auto& frame : analysis.frames) {
        frame.jointVelocities.assign(skeleton.joints.size(), {});
        frame.jointAccelerations.assign(skeleton.joints.size(), {});
    }

    for (size_t frameIndex = 1; frameIndex < analysis.frames.size(); ++frameIndex) {
        const double dt = std::max(analysis.frames[frameIndex].timeSeconds -
                                       analysis.frames[frameIndex - 1].timeSeconds,
                                   0.000001);
        for (size_t jointIndex = 0; jointIndex < skeleton.joints.size(); ++jointIndex) {
            analysis.frames[frameIndex].jointVelocities[jointIndex] =
                (analysis.frames[frameIndex].rootRelativeJointPositions[jointIndex] -
                 analysis.frames[frameIndex - 1].rootRelativeJointPositions[jointIndex]) / static_cast<float>(dt);
        }
    }

    for (size_t frameIndex = 2; frameIndex < analysis.frames.size(); ++frameIndex) {
        const double dt = std::max(analysis.frames[frameIndex].timeSeconds -
                                       analysis.frames[frameIndex - 1].timeSeconds,
                                   0.000001);
        for (size_t jointIndex = 0; jointIndex < skeleton.joints.size(); ++jointIndex) {
            analysis.frames[frameIndex].jointAccelerations[jointIndex] =
                (analysis.frames[frameIndex].jointVelocities[jointIndex] -
                 analysis.frames[frameIndex - 1].jointVelocities[jointIndex]) / static_cast<float>(dt);
        }
    }

    if (!analysis.frames.empty()) {
        const auto& firstFrame = analysis.frames.front();
        for (const auto& frame : analysis.frames) {
            for (size_t jointIndex = 0; jointIndex < skeleton.joints.size(); ++jointIndex) {
                analysis.maxRootRelativeDisplacement = std::max(
                    analysis.maxRootRelativeDisplacement,
                    (frame.rootRelativeJointPositions[jointIndex] -
                     firstFrame.rootRelativeJointPositions[jointIndex]).length());
            }
        }
    }

    return analysis;
}

std::vector<ChainMotionFeatures> SkeletonAnalysis::computeChainMotionFeatures(const std::vector<SkeletonAnalysisChain>& chains,
                                                                              const SkeletonMotionAnalysis& motion)
{
    std::vector<ChainMotionFeatures> features;
    features.reserve(chains.size());

    if (!motion.hasAnimation || motion.frames.size() < 2) {
        for (const auto& chain : chains) {
            ChainMotionFeatures chainFeatures;
            chainFeatures.chainId = chain.id;
            features.push_back(chainFeatures);
        }
        return features;
    }

    std::vector<float> heights;
    heights.reserve(motion.frames.size() * motion.frames.front().globalJointPositions.size());
    for (const auto& frame : motion.frames) {
        for (const auto& position : frame.globalJointPositions) {
            heights.push_back(position.y());
        }
    }
    std::sort(heights.begin(), heights.end());
    const float groundHeight = heights.empty()
        ? 0.0f
        : heights[std::min(static_cast<size_t>(heights.size() * SkeletonAnalysisConfig::groundHeightPercentile), heights.size() - 1)];

    for (const auto& chain : chains) {
        ChainMotionFeatures chainFeatures;
        chainFeatures.chainId = chain.id;

        if (chain.startJointId < 0 ||
            chain.endJointId < 0 ||
            chain.startJointId >= static_cast<int>(motion.frames.front().rootRelativeJointPositions.size()) ||
            chain.endJointId >= static_cast<int>(motion.frames.front().rootRelativeJointPositions.size())) {
            features.push_back(chainFeatures);
            continue;
        }

        const size_t startIndex = static_cast<size_t>(chain.startJointId);
        const size_t endIndex = static_cast<size_t>(chain.endJointId);
        const QVector3D firstEndpoint = motion.frames.front().rootRelativeJointPositions[endIndex];
        const QVector3D firstDirection = motion.frames.front().rootRelativeJointPositions[endIndex] -
            motion.frames.front().rootRelativeJointPositions[startIndex];
        const QVector3D firstDirectionNormalized = firstDirection.length() > 0.0f ? firstDirection.normalized() : QVector3D();

        QVector3D previousEndpoint = firstEndpoint;
        QVector3D previousGlobalEndpoint = motion.frames.front().globalJointPositions[endIndex];
        bool previousContact = false;
        for (size_t frameIndex = 0; frameIndex < motion.frames.size(); ++frameIndex) {
            const auto& frame = motion.frames[frameIndex];
            if (endIndex >= frame.rootRelativeJointPositions.size() || startIndex >= frame.rootRelativeJointPositions.size()) {
                continue;
            }

            const QVector3D endpoint = frame.rootRelativeJointPositions[endIndex];
            chainFeatures.endpointAmplitude = std::max(chainFeatures.endpointAmplitude, (endpoint - firstEndpoint).length());
            if (frameIndex > 0) {
                chainFeatures.endpointPathLength += (endpoint - previousEndpoint).length();
            }
            previousEndpoint = endpoint;

            if (chain.isTerminal && endIndex < frame.globalJointPositions.size()) {
                const QVector3D globalEndpoint = frame.globalJointPositions[endIndex];
                float worldSpeed = 0.0f;
                if (frameIndex > 0) {
                    const double dt = std::max(frame.timeSeconds - motion.frames[frameIndex - 1].timeSeconds, 0.000001);
                    worldSpeed = (globalEndpoint - previousGlobalEndpoint).length() / static_cast<float>(dt);
                }

                const float heightAboveGround = globalEndpoint.y() - groundHeight;
                const float heightEpsilon = std::max(chain.length * SkeletonAnalysisConfig::contactHeightChainLengthFactor, 0.001f);
                const float velocityEpsilon = std::max(chain.length * SkeletonAnalysisConfig::contactVelocityChainLengthFactor, 0.001f);
                const bool contact = heightAboveGround <= heightEpsilon && worldSpeed <= velocityEpsilon;
                if (contact) {
                    chainFeatures.contactRatio += 1.0f;
                    if (!previousContact) {
                        ++chainFeatures.contactSegments;
                        if (chainFeatures.firstContactPhase < 0.0f && motion.durationSeconds > 0.0) {
                            chainFeatures.firstContactPhase = static_cast<float>(frame.timeSeconds / motion.durationSeconds);
                        }
                    }
                }
                previousContact = contact;
                previousGlobalEndpoint = globalEndpoint;
            }

            const QVector3D direction = frame.rootRelativeJointPositions[endIndex] -
                frame.rootRelativeJointPositions[startIndex];
            if (firstDirectionNormalized.length() > 0.0f && direction.length() > 0.0f) {
                const float dot = std::clamp(QVector3D::dotProduct(firstDirectionNormalized, direction.normalized()), -1.0f, 1.0f);
                const float angleRadians = std::acos(dot);
                constexpr float radiansToDegrees = 57.29577951308232f;
                chainFeatures.angularRangeDegrees = std::max(chainFeatures.angularRangeDegrees, angleRadians * radiansToDegrees);
            }
        }

        chainFeatures.meanEndpointVelocity = motion.durationSeconds > 0.0
            ? chainFeatures.endpointPathLength / static_cast<float>(motion.durationSeconds)
            : 0.0f;
        if (chain.isTerminal) {
            chainFeatures.contactRatio /= static_cast<float>(motion.frames.size());
            chainFeatures.contactDurationSeconds = chainFeatures.contactRatio * static_cast<float>(motion.durationSeconds);
        }

        const float lengthScale = std::max(chain.length, 0.000001f);
        const float amplitudeScore = std::clamp(chainFeatures.endpointAmplitude / lengthScale, 0.0f, 1.5f) / 1.5f;
        const float pathScore = std::clamp(chainFeatures.endpointPathLength / (lengthScale * 3.0f), 0.0f, 1.0f);
        const float angularScore = std::clamp(chainFeatures.angularRangeDegrees / 90.0f, 0.0f, 1.0f);
        const float contactScore = std::clamp(chainFeatures.contactRatio, 0.0f, 1.0f);
        const float noContactScore = 1.0f - contactScore;
        const float pairedScore = chain.pairId >= 0 ? chain.pairConfidence : 0.0f;
        const float centerlineScore = chain.isCenterlineCandidate ? chain.centerlineScore : 0.0f;
        const float appendageStatic = chain.staticRoleScores.appendage;
        const float terminalScore = chain.isTerminal ? 1.0f : 0.0f;

        const float supportLimb = terminalScore *
            (0.50f * contactScore +
             0.20f * pairedScore +
             0.20f * appendageStatic +
             0.10f * pathScore);
        const float manipulator = noContactScore *
            (0.35f * appendageStatic +
             0.25f * amplitudeScore +
             0.20f * angularScore +
             0.20f * terminalScore);
        const float propulsor = noContactScore *
            (0.30f * pairedScore +
             0.30f * angularScore +
             0.25f * amplitudeScore +
             0.15f * pathScore);
        const float balanceTail = noContactScore * terminalScore *
            (0.35f * centerlineScore +
             0.25f * chain.staticRoleScores.tailCandidate +
             0.20f * amplitudeScore +
             0.20f * angularScore);
        const float sensorHead = noContactScore * terminalScore *
            (0.40f * chain.staticRoleScores.headCandidate +
             0.20f * centerlineScore +
             0.20f * angularScore +
             0.20f * (1.0f - pathScore));
        const float passiveSecondary = noContactScore *
            (0.35f * chain.staticRoleScores.accessory +
             0.25f * amplitudeScore +
             0.20f * (1.0f - angularScore) +
             0.20f * terminalScore);
        const float controlHelper = chain.staticRoleScores.accessory *
            (0.45f * (1.0f - amplitudeScore) +
             0.35f * (1.0f - pathScore) +
             0.20f * noContactScore);

        chainFeatures.motionRoleScores = normalizedMotionScores(supportLimb,
                                                                 manipulator,
                                                                 propulsor,
                                                                 balanceTail,
                                                                 sensorHead,
                                                                 passiveSecondary,
                                                                 controlHelper,
                                                                 motion.hasAnimation);
        chainFeatures.motionTopRole = topMotionRole(chainFeatures.motionRoleScores,
                                                     &chainFeatures.motionConfidence,
                                                     &chainFeatures.motionSecondRole,
                                                     &chainFeatures.motionSecondConfidence);

        const float centerlineConflict = chain.staticRoleScores.centerline *
            (chainFeatures.motionRoleScores.supportLimb +
             chainFeatures.motionRoleScores.manipulator +
             chainFeatures.motionRoleScores.propulsor);
        const float appendageConflict = chain.staticRoleScores.appendage *
            (chainFeatures.motionRoleScores.balanceTail +
             chainFeatures.motionRoleScores.sensorHead);
        chainFeatures.evidenceConflict = std::clamp(centerlineConflict + appendageConflict, 0.0f, 1.0f);

        const float finalCenterline = 0.75f * chain.staticRoleScores.centerline +
            0.25f * (chainFeatures.motionRoleScores.sensorHead + chainFeatures.motionRoleScores.balanceTail);
        const float finalSupportLimb = 0.35f * chain.staticRoleScores.appendage +
            0.65f * chainFeatures.motionRoleScores.supportLimb;
        const float finalManipulator = 0.40f * chain.staticRoleScores.appendage +
            0.60f * chainFeatures.motionRoleScores.manipulator;
        const float finalPropulsor = 0.30f * chain.staticRoleScores.appendage +
            0.70f * chainFeatures.motionRoleScores.propulsor;
        const float finalBalanceTail = 0.35f * chain.staticRoleScores.tailCandidate +
            0.65f * chainFeatures.motionRoleScores.balanceTail;
        const float finalSensorHead = 0.35f * chain.staticRoleScores.headCandidate +
            0.65f * chainFeatures.motionRoleScores.sensorHead;
        const float finalPassiveSecondary = 0.45f * chain.staticRoleScores.accessory +
            0.55f * chainFeatures.motionRoleScores.passiveSecondary;
        const float finalControlHelper = 0.45f * chain.staticRoleScores.accessory +
            0.55f * chainFeatures.motionRoleScores.controlHelper;
        const float finalTerminalEffector = 0.65f * chain.staticRoleScores.terminalEffector +
            0.20f * chainFeatures.motionRoleScores.supportLimb +
            0.15f * chainFeatures.motionRoleScores.manipulator;
        const float finalAccessory = 0.70f * chain.staticRoleScores.accessory +
            0.30f * chainFeatures.motionRoleScores.passiveSecondary;

        chainFeatures.finalRoleScores = normalizedFinalScores(finalCenterline,
                                                              finalSupportLimb,
                                                              finalManipulator,
                                                              finalPropulsor,
                                                              finalBalanceTail,
                                                              finalSensorHead,
                                                              finalPassiveSecondary,
                                                              finalControlHelper,
                                                              finalTerminalEffector,
                                                              finalAccessory,
                                                              chainFeatures.evidenceConflict);
        chainFeatures.finalTopRole = topFinalRole(chainFeatures.finalRoleScores,
                                                   &chainFeatures.finalConfidence,
                                                   &chainFeatures.finalSecondRole,
                                                   &chainFeatures.finalSecondConfidence);
        chainFeatures.finalTopGap = chainFeatures.finalConfidence - chainFeatures.finalSecondConfidence;
        features.push_back(chainFeatures);
    }

    return features;
}
