#pragma once

#include <QQuaternion>
#include <QVector3D>

#include <string>
#include <vector>

struct Joint {
    int id = -1;
    std::string name;
    int parentId = -1;
    std::vector<int> children;
    QVector3D localPosition;
    QQuaternion localRotation;
    QVector3D globalPosition;
    QQuaternion globalRotation;
    bool isLeaf = false;
};

class Skeleton {
public:
    std::vector<Joint> joints;

    void clearDerivedData();
    void computeChildren();
    void computeGlobalTransforms();
    void computeLeafFlags();
    std::vector<int> descendantIds(int jointId);
    std::vector<int> jointIdsForRemoval(int jointId);
    int removeJointSubtree(int jointId);

    bool empty() const;
    QVector3D center() const;
    float radius() const;
};
