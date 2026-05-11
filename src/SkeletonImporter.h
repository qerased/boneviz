#pragma once

#include "Skeleton.h"

#include <QString>

#include <optional>

class aiNode;
class aiScene;
class QMatrix4x4;

class SkeletonImporter {
public:
    std::optional<Skeleton> loadFromFile(const QString& path);
    QString lastError() const;

private:
    void importNode(const aiNode* node, int parentId, Skeleton& skeleton, const QMatrix4x4& inheritedTransform);
    void importAnimations(const aiScene* scene, Skeleton& skeleton);

    QString m_lastError;
};
