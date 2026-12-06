#pragma once

#include <QQuaternion>
#include <QVector3D>

#include <string>
#include <vector>

struct VectorKeyframe {
    double time = 0.0;
    QVector3D value;
};

struct RotationKeyframe {
    double time = 0.0;
    QQuaternion value;
};

struct JointAnimationChannel {
    int jointId = -1;
    std::vector<VectorKeyframe> positions;
    std::vector<RotationKeyframe> rotations;
};

struct SkeletonAnimation {
    std::string name;
    double duration = 0.0;
    double ticksPerSecond = 1.0;
    std::vector<JointAnimationChannel> channels;
};

struct Joint {
    int id = -1;
    std::string name;
    int parentId = -1;
    std::vector<int> children;
    QVector3D restLocalPosition;
    QQuaternion restLocalRotation;
    QVector3D localPosition;
    QQuaternion localRotation;
    QVector3D globalPosition;
    QQuaternion globalRotation;
    bool isLeaf = false;
};

enum class AnimationTimeMode { Loop, Clamp };

class Skeleton {
public:
    std::vector<Joint> joints;
    std::vector<SkeletonAnimation> animations;

    void clearDerivedData();
    void computeChildren();
    void computeGlobalTransforms();
    void computeLeafFlags();
    void resetPose();
    bool applyAnimation(size_t animationIndex, double timeInSeconds,
                        AnimationTimeMode mode = AnimationTimeMode::Loop);
    bool hasAnimations() const;
    double animationDurationSeconds(size_t animationIndex) const;
    std::vector<int> descendantIds(int jointId);
    std::vector<int> jointIdsForRemoval(int jointId);
    int removeJointSubtree(int jointId);

    bool empty() const;
    QVector3D center() const;
    float radius() const;
};
