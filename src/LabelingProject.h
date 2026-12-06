#pragma once

#include "labeling/SkeletonLabeling.h"
#include <QJsonObject>
#include <QStringList>
#include <map>
#include <optional>

// A project stores a labeling snapshot, never a modified skeleton or animation.
// IDs are paths in the imported hierarchy, including sibling ordinals. They are
// scoped to the exact asset hash and importer version (not portable rig IDs).
struct LabelingProject {
    QString assetPath;
    QByteArray assetSha256;
    QString algorithmId = QStringLiteral("diagnostic-semantic");
    QString algorithmVersion = QStringLiteral("1");
    QJsonObject algorithmConfig;
    int clipIndex = -1;
    QStringList jointPaths;
    std::vector<int> parentIds;
    SkeletonLabeling automatic;
    std::map<int, BoneCategory> overrides;

    SkeletonLabeling effectiveLabels() const;
    static QStringList pathsForSkeleton(const Skeleton& skeleton);
    bool matchesSkeleton(const Skeleton& skeleton, QString* error) const;
    static QByteArray hashAsset(const QString& path, QString* error);
    // Main file plus local glTF/GLB buffers and images; data URIs are embedded.
    static QStringList assetFiles(const QString& path, QString* error);
    bool save(const QString& path, QString* error) const;
    // Resolves assetPath relative to JSON, verifies the asset hash before return.
    static std::optional<LabelingProject> load(const QString& path, QString* error);
};
