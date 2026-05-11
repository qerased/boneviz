#include "SkeletonImporter.h"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <QMatrix4x4>

#include <unordered_map>

namespace {
QMatrix4x4 toQtMatrix(const aiMatrix4x4& m)
{
    return QMatrix4x4(m.a1, m.a2, m.a3, m.a4,
                      m.b1, m.b2, m.b3, m.b4,
                      m.c1, m.c2, m.c3, m.c4,
                      m.d1, m.d2, m.d3, m.d4);
}

QQuaternion rotationFromMatrix(const QMatrix4x4& matrix)
{
    QVector3D x(matrix(0, 0), matrix(1, 0), matrix(2, 0));
    QVector3D y(matrix(0, 1), matrix(1, 1), matrix(2, 1));
    QVector3D z(matrix(0, 2), matrix(1, 2), matrix(2, 2));

    if (!qFuzzyIsNull(x.length())) {
        x.normalize();
    }
    if (!qFuzzyIsNull(y.length())) {
        y.normalize();
    }
    if (!qFuzzyIsNull(z.length())) {
        z.normalize();
    }

    QMatrix3x3 normal;
    normal(0, 0) = x.x();
    normal(1, 0) = x.y();
    normal(2, 0) = x.z();
    normal(0, 1) = y.x();
    normal(1, 1) = y.y();
    normal(2, 1) = y.z();
    normal(0, 2) = z.x();
    normal(1, 2) = z.y();
    normal(2, 2) = z.z();
    return QQuaternion::fromRotationMatrix(normal).normalized();
}

QVector3D toQtVector(const aiVector3D& v)
{
    return QVector3D(v.x, v.y, v.z);
}

QQuaternion toQtQuaternion(const aiQuaternion& q)
{
    return QQuaternion(q.w, q.x, q.y, q.z).normalized();
}

std::string nodeName(const aiNode* node)
{
    return node && node->mName.length > 0 ? node->mName.C_Str() : std::string();
}

bool isAssimpFbxHelperName(const std::string& name)
{
    return name.find("_$AssimpFbx$_") != std::string::npos ||
        name.find("$AssimpFbx$") != std::string::npos;
}

bool shouldImportAsJoint(const aiNode* node)
{
    const std::string name = nodeName(node);
    if (name.empty()) {
        return false;
    }
    if (name == "RootNode") {
        return false;
    }
    if (isAssimpFbxHelperName(name)) {
        return false;
    }
    return true;
}
}

std::optional<Skeleton> SkeletonImporter::loadFromFile(const QString& path)
{
    m_lastError.clear();

    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(path.toStdString(),
                                             aiProcess_ValidateDataStructure |
                                                 aiProcess_LimitBoneWeights);

    if (!scene || !scene->mRootNode) {
        m_lastError = QString::fromUtf8(importer.GetErrorString());
        if (m_lastError.isEmpty()) {
            m_lastError = QStringLiteral("Assimp could not read this file.");
        }
        return std::nullopt;
    }

    Skeleton skeleton;
    QMatrix4x4 identity;
    identity.setToIdentity();
    importNode(scene->mRootNode, -1, skeleton, identity);

    if (skeleton.joints.empty()) {
        m_lastError = QStringLiteral("The file did not contain a node hierarchy.");
        return std::nullopt;
    }

    importAnimations(scene, skeleton);
    skeleton.computeGlobalTransforms();
    skeleton.computeLeafFlags();
    return skeleton;
}

QString SkeletonImporter::lastError() const
{
    return m_lastError;
}

void SkeletonImporter::importNode(const aiNode* node, int parentId, Skeleton& skeleton, const QMatrix4x4& inheritedTransform)
{
    const QMatrix4x4 localTransform = inheritedTransform * toQtMatrix(node->mTransformation);
    int childParentId = parentId;
    QMatrix4x4 childInheritedTransform;
    childInheritedTransform.setToIdentity();

    if (shouldImportAsJoint(node)) {
        const int id = static_cast<int>(skeleton.joints.size());

        Joint joint;
        joint.id = id;
        joint.name = nodeName(node);
        joint.parentId = parentId;
        joint.restLocalPosition = QVector3D(localTransform(0, 3), localTransform(1, 3), localTransform(2, 3));
        joint.restLocalRotation = rotationFromMatrix(localTransform);
        joint.localPosition = joint.restLocalPosition;
        joint.localRotation = joint.restLocalRotation;
        skeleton.joints.push_back(joint);

        childParentId = id;
    } else {
        childInheritedTransform = localTransform;
    }

    for (unsigned int i = 0; i < node->mNumChildren; ++i) {
        importNode(node->mChildren[i], childParentId, skeleton, childInheritedTransform);
    }
}

void SkeletonImporter::importAnimations(const aiScene* scene, Skeleton& skeleton)
{
    if (!scene || scene->mNumAnimations == 0) {
        return;
    }

    std::unordered_map<std::string, int> jointIdByName;
    jointIdByName.reserve(skeleton.joints.size());
    for (const auto& joint : skeleton.joints) {
        jointIdByName[joint.name] = joint.id;
    }

    skeleton.animations.clear();
    skeleton.animations.reserve(scene->mNumAnimations);

    for (unsigned int animationIndex = 0; animationIndex < scene->mNumAnimations; ++animationIndex) {
        const aiAnimation* source = scene->mAnimations[animationIndex];
        if (!source) {
            continue;
        }

        SkeletonAnimation animation;
        animation.name = source->mName.length > 0
            ? source->mName.C_Str()
            : std::string("Animation ") + std::to_string(animationIndex + 1);
        animation.duration = source->mDuration;
        animation.ticksPerSecond = source->mTicksPerSecond > 0.0 ? source->mTicksPerSecond : 25.0;
        animation.channels.reserve(source->mNumChannels);

        for (unsigned int channelIndex = 0; channelIndex < source->mNumChannels; ++channelIndex) {
            const aiNodeAnim* sourceChannel = source->mChannels[channelIndex];
            if (!sourceChannel) {
                continue;
            }

            const auto jointIt = jointIdByName.find(sourceChannel->mNodeName.C_Str());
            if (jointIt == jointIdByName.end()) {
                continue;
            }

            JointAnimationChannel channel;
            channel.jointId = jointIt->second;
            channel.positions.reserve(sourceChannel->mNumPositionKeys);
            channel.rotations.reserve(sourceChannel->mNumRotationKeys);

            for (unsigned int keyIndex = 0; keyIndex < sourceChannel->mNumPositionKeys; ++keyIndex) {
                const auto& key = sourceChannel->mPositionKeys[keyIndex];
                channel.positions.push_back({ key.mTime, toQtVector(key.mValue) });
            }

            for (unsigned int keyIndex = 0; keyIndex < sourceChannel->mNumRotationKeys; ++keyIndex) {
                const auto& key = sourceChannel->mRotationKeys[keyIndex];
                channel.rotations.push_back({ key.mTime, toQtQuaternion(key.mValue) });
            }

            if (!channel.positions.empty() || !channel.rotations.empty()) {
                animation.channels.push_back(std::move(channel));
            }
        }

        if (!animation.channels.empty()) {
            skeleton.animations.push_back(std::move(animation));
        }
    }
}
