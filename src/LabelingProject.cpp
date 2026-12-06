#include "LabelingProject.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>
#include <QUrl>
#include <QtEndian>
#include <cmath>
#include <limits>

namespace {
constexpr int schemaVersion = 1;
const QString importerVersion = QStringLiteral("boneviz-assimp-hierarchy-v1");
bool fail(QString* error, const QString& message)
{
    if (error) *error = message;
    return false;
}
bool categoryValid(BoneCategory value)
{
    return value >= BoneCategory::Unknown && value <= BoneCategory::Tail;
}
std::optional<BoneCategory> category(const QJsonValue& value)
{
    if (!value.isString()) return {};
    for (int i = 0; i <= static_cast<int>(BoneCategory::Tail); ++i) {
        const auto candidate = static_cast<BoneCategory>(i);
        if (boneCategoryName(candidate) == value.toString()) return candidate;
    }
    return {};
}
bool integer(const QJsonValue& value, int minimum, int maximum)
{
    if (!value.isDouble()) return false;
    const double n = value.toDouble();
    return std::isfinite(n) && n >= minimum && n <= maximum && std::floor(n) == n;
}
bool valid(const LabelingProject& project, QString* error)
{
    const auto count = project.jointPaths.size();
    if (count == 0 || count != static_cast<qsizetype>(project.parentIds.size()) ||
        count != static_cast<qsizetype>(project.automatic.categories.size()))
        return fail(error, QStringLiteral("Project joint and label counts are inconsistent or empty."));
    QSet<QString> ids;
    for (qsizetype i = 0; i < count; ++i) {
        const QString& id = project.jointPaths[i];
        if (id.isEmpty() || ids.contains(id)) return fail(error, QStringLiteral("Empty or duplicate joint ID."));
        ids.insert(id);
        // Imported hierarchy is preorder; this also rules out cycles.
        if (project.parentIds[i] < -1 || project.parentIds[i] >= i)
            return fail(error, QStringLiteral("Invalid joint parent order."));
        if (!categoryValid(project.automatic.categories[i])) return fail(error, QStringLiteral("Invalid automatic category."));
    }
    for (const auto& [id, label] : project.overrides) {
        if (id < 0 || id >= count || !categoryValid(label)) return fail(error, QStringLiteral("Invalid manual override."));
    }
    if (project.algorithmId.isEmpty() || project.algorithmVersion.isEmpty() || project.clipIndex < -1)
        return fail(error, QStringLiteral("Missing or invalid algorithm metadata."));
    if (project.assetPath.isEmpty() || project.assetSha256.size() != 64)
        return fail(error, QStringLiteral("Missing asset path or SHA-256."));
    for (const char c : project.assetSha256) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return fail(error, QStringLiteral("Malformed SHA-256."));
    }
    return true;
}
}

SkeletonLabeling LabelingProject::effectiveLabels() const
{
    SkeletonLabeling result = automatic;
    for (const auto& [id, value] : overrides) {
        if (id >= 0 && id < static_cast<int>(result.categories.size())) result.categories[id] = value;
    }
    return result;
}

QStringList LabelingProject::pathsForSkeleton(const Skeleton& skeleton)
{
    QStringList paths;
    std::map<int, int> siblingOrdinals;
    for (const auto& joint : skeleton.joints) {
        if (joint.id != paths.size() || joint.parentId < -1 || joint.parentId >= paths.size()) return {};
        const QString parent = joint.parentId < 0 ? QString() : paths[joint.parentId];
        paths.push_back(parent + QLatin1Char('/') + QString::fromLatin1(QUrl::toPercentEncoding(QString::fromStdString(joint.name)))
                        + QStringLiteral("[%1]").arg(siblingOrdinals[joint.parentId]++));
    }
    return paths;
}

bool LabelingProject::matchesSkeleton(const Skeleton& skeleton, QString* error) const
{
    if (!valid(*this, error)) return false;
    if (pathsForSkeleton(skeleton) != jointPaths)
        return fail(error, QStringLiteral("Imported joint identities differ from this project. The importer or hierarchy has changed."));
    for (size_t i = 0; i < skeleton.joints.size(); ++i) {
        if (skeleton.joints[i].parentId != parentIds[i]) return fail(error, QStringLiteral("Imported joint parents differ from this project."));
    }
    if (clipIndex >= static_cast<int>(skeleton.animations.size())) return fail(error, QStringLiteral("Project animation clip is missing."));
    return true;
}

QStringList LabelingProject::assetFiles(const QString& path, QString* error)
{
    if (error) error->clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { fail(error, QStringLiteral("Cannot read source asset: %1").arg(file.errorString())); return {}; }
    QStringList files{QFileInfo(path).absoluteFilePath()};
    const auto suffix = QFileInfo(path).suffix().toLower();
    if (suffix != QStringLiteral("gltf") && suffix != QStringLiteral("glb")) return files;
    QByteArray json;
    if (suffix == QStringLiteral("glb")) {
        const auto header = file.read(20);
        if (header.size() != 20 || header.left(4) != "glTF" ||
            qFromLittleEndian<quint32>(header.constData() + 4) != 2 ||
            qFromLittleEndian<quint32>(header.constData() + 16) != 0x4e4f534a) {
            fail(error, QStringLiteral("Invalid GLB header/JSON chunk.")); return {};
        }
        const quint32 size = qFromLittleEndian<quint32>(header.constData() + 12);
        if (size > 64 * 1024 * 1024 || size > file.size() - 20) {
            fail(error, QStringLiteral("Invalid or oversized GLB JSON chunk.")); return {};
        }
        json = file.read(size);
    } else {
        if (file.size() > 64 * 1024 * 1024) { fail(error, QStringLiteral("glTF JSON exceeds 64 MiB.")); return {}; }
        json = file.readAll();
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(json, &parseError);
    if (!document.isObject() || parseError.error != QJsonParseError::NoError) {
        fail(error, QStringLiteral("Invalid glTF JSON.")); return {};
    }
    for (const auto* key : {"buffers", "images"}) {
        for (const auto& entry : document.object()[key].toArray()) {
            const QJsonValue value = entry.toObject()["uri"];
            if (value.isUndefined()) continue; // Binary chunk or bufferView.
            if (!value.isString()) { fail(error, QStringLiteral("Invalid glTF URI.")); return {}; }
            const auto uri = QUrl(value.toString(), QUrl::StrictMode);
            if (uri.scheme() == QStringLiteral("data")) continue;
            if (!uri.isValid() || !uri.scheme().isEmpty() || !uri.authority().isEmpty() ||
                uri.hasQuery() || uri.hasFragment() || uri.path().isEmpty()) {
                fail(error, QStringLiteral("Only embedded or local glTF dependencies are supported.")); return {};
            }
            const QString dependency = QFileInfo(path).absoluteDir().absoluteFilePath(uri.path(QUrl::FullyDecoded));
            if (!files.contains(dependency)) files.append(dependency);
        }
    }
    return files;
}

QByteArray LabelingProject::hashAsset(const QString& path, QString* error)
{
    const auto files = assetFiles(path, error);
    if (files.empty()) return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    // Keep ordinary file SHA-256 for self-contained assets; dependencies use a
    // versioned, length-framed content digest in their declaration order.
    if (files.size() > 1) hash.addData(QByteArray("BoneViz asset set v1\0", 21));
    for (const auto& filename : files) {
        QFile file(filename);
        if (!file.open(QIODevice::ReadOnly)) { fail(error, file.errorString()); return {}; }
        if (files.size() > 1) hash.addData(QByteArray::number(file.size()) + ':');
        if (!hash.addData(&file)) { fail(error, QStringLiteral("Cannot hash source asset.")); return {}; }
    }
    return hash.result().toHex();
}

bool LabelingProject::save(const QString& path, QString* error) const
{
    if (error) error->clear();
    if (!valid(*this, error)) return false;
    const QByteArray hash = hashAsset(assetPath, error);
    if (hash.isEmpty()) return false;
    if (hash != assetSha256) return fail(error, QStringLiteral("Source asset SHA-256 mismatch. Original file has changed; project was not saved."));
    for (const auto& source : assetFiles(assetPath, error)) {
        if (QFileInfo(path).absoluteFilePath() == QFileInfo(source).absoluteFilePath() ||
            (!QFileInfo(path).canonicalFilePath().isEmpty() && QFileInfo(path).canonicalFilePath() == QFileInfo(source).canonicalFilePath()))
            return fail(error, QStringLiteral("Choose a project JSON path different from the source asset and its dependencies."));
    }
    QJsonArray joints;
    const auto effective = effectiveLabels();
    for (qsizetype i = 0; i < jointPaths.size(); ++i) {
        QJsonObject joint {{"id", jointPaths[i]}, {"parent", parentIds[i]},
                           {"automatic", boneCategoryName(automatic.categories[i])},
                           {"effective", boneCategoryName(effective.categories[i])}};
        const auto it = overrides.find(static_cast<int>(i));
        joint["override"] = it == overrides.end() ? QJsonValue(QJsonValue::Null) : QJsonValue(boneCategoryName(it->second));
        joints.append(joint);
    }
    const QJsonObject root {
        {"schemaVersion", schemaVersion},
        {"asset", QJsonObject {{"path", QFileInfo(path).absoluteDir().relativeFilePath(QFileInfo(assetPath).absoluteFilePath())},
                               {"sha256", QString::fromLatin1(assetSha256)}}},
        {"importer", importerVersion},
        {"coordinates", QStringLiteral("as-imported")},
        {"algorithm", QJsonObject {{"id", algorithmId}, {"version", algorithmVersion}, {"config", algorithmConfig}}},
        {"clipIndex", clipIndex}, {"joints", joints}
    };
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return fail(error, file.errorString());
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) return fail(error, file.errorString());
    if (!file.commit()) return fail(error, file.errorString());
    return true;
}

std::optional<LabelingProject> LabelingProject::load(const QString& path, QString* error)
{
    if (error) error->clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { fail(error, file.errorString()); return {}; }
    if (file.size() > 64 * 1024 * 1024) { fail(error, QStringLiteral("Project JSON exceeds 64 MiB.")); return {}; }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        fail(error, QStringLiteral("Invalid project JSON: %1").arg(parseError.errorString())); return {};
    }
    const auto root = document.object();
    if (!integer(root["schemaVersion"], schemaVersion, schemaVersion)) {
        fail(error, QStringLiteral("Unsupported project schemaVersion (expected 1).")); return {};
    }
    if (root["importer"].toString() != importerVersion || root["coordinates"].toString() != QStringLiteral("as-imported")) {
        fail(error, QStringLiteral("Unsupported importer or coordinate convention.")); return {};
    }
    if (!root["asset"].isObject() || !root["algorithm"].isObject() || !root["joints"].isArray() ||
        !integer(root["clipIndex"], -1, std::numeric_limits<int>::max())) {
        fail(error, QStringLiteral("Missing or malformed project fields.")); return {};
    }
    LabelingProject result;
    const auto asset = root["asset"].toObject();
    if (!asset["path"].isString() || asset["path"].toString().isEmpty() || !asset["sha256"].isString()) {
        fail(error, QStringLiteral("Missing asset path or hash.")); return {};
    }
    result.assetPath = QFileInfo(path).absoluteDir().absoluteFilePath(asset["path"].toString());
    result.assetSha256 = asset["sha256"].toString().toLatin1();
    const auto algorithm = root["algorithm"].toObject();
    if (!algorithm["config"].isObject() || !algorithm["id"].isString() || !algorithm["version"].isString()) {
        fail(error, QStringLiteral("Invalid algorithm metadata.")); return {};
    }
    result.algorithmId = algorithm["id"].toString();
    result.algorithmVersion = algorithm["version"].toString();
    result.algorithmConfig = algorithm["config"].toObject();
    result.clipIndex = root["clipIndex"].toInt();
    const auto joints = root["joints"].toArray();
    for (qsizetype i = 0; i < joints.size(); ++i) {
        const auto joint = joints[i].toObject();
        auto automatic = category(joint["automatic"]);
        auto effective = category(joint["effective"]);
        if (!joint["id"].isString() || !integer(joint["parent"], -1, static_cast<int>(i) - 1) ||
            !automatic || !effective || joint["override"].isUndefined()) {
            fail(error, QStringLiteral("Invalid joint entry %1.").arg(i)); return {};
        }
        result.jointPaths.push_back(joint["id"].toString());
        result.parentIds.push_back(joint["parent"].toInt());
        result.automatic.categories.push_back(*automatic);
        auto override = category(joint["override"]);
        if (!joint["override"].isNull() && !override) { fail(error, QStringLiteral("Invalid override category.")); return {}; }
        if (override) result.overrides[static_cast<int>(i)] = *override;
        if (*effective != override.value_or(*automatic)) { fail(error, QStringLiteral("Effective category disagrees with automatic label and override.")); return {}; }
    }
    if (!valid(result, error)) return {};
    const QByteArray hash = hashAsset(result.assetPath, error);
    if (hash.isEmpty()) return {};
    if (hash != result.assetSha256) { fail(error, QStringLiteral("Source asset SHA-256 mismatch. This project belongs to a different file.")); return {}; }
    return result;
}
