#include "Skeleton.h"
#include "SkeletonAnalysis.h"

#include <cmath>
#include <iostream>

int main()
{
    Skeleton skeleton;
    Joint root;
    root.id = 0;
    root.name = "root";
    skeleton.joints.push_back(root);
    SkeletonAnimation animation;
    animation.duration = 1.0;
    animation.ticksPerSecond = 1.0;
    JointAnimationChannel channel;
    channel.jointId = 0;
    channel.positions = {{0.0, QVector3D(0, 0, 0)}, {1.0, QVector3D(1, 0, 0)}};
    animation.channels.push_back(channel);
    skeleton.animations.push_back(animation);
    skeleton.resetPose();
    const auto motion = SkeletonAnalysis::sampleMotion(skeleton, 0, 3);
    if (std::abs(motion.rootDisplacement - 1.0f) > 1e-6f) {
        std::cerr << "FAIL: non-looping analysis must retain the final root position; displacement="
                  << motion.rootDisplacement << '\n';
        return 1;
    }
    if (motion.frames.size() != 3 ||
        std::abs(motion.frames[1].globalJointPositions[0].x() - 0.5f) > 1e-6f ||
        skeleton.joints[0].globalPosition != QVector3D(0, 0, 0)) {
        std::cerr << "FAIL: interpolation or input immutability\n";
        return 1;
    }
    skeleton.applyAnimation(0, 1.0);
    if (skeleton.joints[0].globalPosition != QVector3D(0, 0, 0)) {
        std::cerr << "FAIL: default playback must still loop\n";
        return 1;
    }
    if (SkeletonAnalysis::sampleMotion(skeleton, 9).hasAnimation) {
        std::cerr << "FAIL: missing clip must not produce motion\n";
        return 1;
    }
    std::cout << "sampling: endpoint, interpolation, immutability and playback passed\n";
}
