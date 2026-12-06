#include "LabelingProject.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <iostream>
#include <cstdlib>

static void require(bool value, const char* message)
{
    if (!value) { std::cerr << message << '\n'; std::exit(1); }
}
static void write(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    require(file.open(QIODevice::WriteOnly), "open fixture");
    require(file.write(bytes) == bytes.size(), "write fixture");
}
int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    require(dir.isValid(), "temporary directory");
    const QString asset = dir.filePath("rig.fbx");
    const QString json = dir.filePath("rig.json");
    write(asset, "fixture bytes");
    QString error;
    LabelingProject project;
    project.assetPath = asset;
    project.assetSha256 = LabelingProject::hashAsset(asset, &error);
    project.jointPaths = {"/root[0]", "/root[0]/joint[0]"};
    project.parentIds = {-1, 0};
    project.automatic.categories = {BoneCategory::Root, BoneCategory::Arm};
    project.overrides[1] = BoneCategory::Wing;
    require(project.save(json, &error), "save roundtrip");
    auto loaded = LabelingProject::load(json, &error);
    require(loaded.has_value(), "load roundtrip");
    require(loaded->assetSha256 == project.assetSha256, "hash roundtrip");
    require(loaded->jointPaths == project.jointPaths, "IDs roundtrip");
    require(loaded->overrides == project.overrides, "overrides roundtrip");
    require(loaded->effectiveLabels().categories[1] == BoneCategory::Wing, "effective label");
    loaded->automatic.categories[1] = BoneCategory::Leg;
    require(loaded->effectiveLabels().categories[1] == BoneCategory::Wing, "recalculation preserves override");
    loaded->overrides.erase(1);
    require(loaded->effectiveLabels().categories[1] == BoneCategory::Leg, "reset to automatic");
    QFile input(json); require(input.open(QIODevice::ReadOnly), "read JSON");
    const auto valid = QJsonDocument::fromJson(input.readAll()).object(); input.close();
    auto reject = [&](QJsonObject value, const char* message) {
        write(json, QJsonDocument(value).toJson());
        require(!LabelingProject::load(json, &error), message);
        require(!error.isEmpty(), "failure includes reason");
    };
    auto changed = valid; changed["schemaVersion"] = 999; reject(changed, "reject schema version");
    changed = valid; changed["schemaVersion"] = 1.5; reject(changed, "reject fractional schema");
    changed = valid; changed.remove("asset"); reject(changed, "reject missing asset");
    changed = valid; changed["joints"] = QJsonArray{}; reject(changed, "reject empty joints");
    auto joints = valid["joints"].toArray();
    auto joint = joints[1].toObject(); joint["automatic"] = "Invalid"; joints[1] = joint;
    changed = valid; changed["joints"] = joints; reject(changed, "reject invalid category");
    joints = valid["joints"].toArray(); joint = joints[1].toObject(); joint["effective"] = "Foot"; joints[1] = joint;
    changed = valid; changed["joints"] = joints; reject(changed, "reject inconsistent effective label");
    joints = valid["joints"].toArray(); joint = joints[1].toObject(); joint["id"] = joints[0].toObject()["id"]; joints[1] = joint;
    changed = valid; changed["joints"] = joints; reject(changed, "reject duplicate ID");
    write(json, "{broken"); require(!LabelingProject::load(json, &error), "reject invalid JSON");
    write(json, QJsonDocument(valid).toJson());
    write(asset, "different bytes"); require(!LabelingProject::load(json, &error), "reject hash mismatch");
    require(!project.save(json, &error), "do not save changed asset");
    write(asset, "fixture bytes");
    require(LabelingProject::load(json, &error).has_value(), "failed save preserves existing JSON");
    Skeleton rig;
    Joint root; root.id = 0; root.name = "root"; root.parentId = -1;
    Joint child; child.id = 1; child.name = "joint"; child.parentId = 0;
    rig.joints = {root, child};
    project.jointPaths = LabelingProject::pathsForSkeleton(rig);
    require(project.matchesSkeleton(rig, &error), "match imported structure");
    rig.joints[1].name = "renamed";
    require(!project.matchesSkeleton(rig, &error), "reject imported identity mismatch");
    const QString gltf = dir.filePath("external.gltf");
    const QString buffer = dir.filePath("animation.bin");
    write(gltf, R"({"asset":{"version":"2.0"},"buffers":[{"uri":"animation.bin","byteLength":4}]})");
    write(buffer, "1234");
    const auto firstHash = LabelingProject::hashAsset(gltf, &error);
    write(buffer, "5678");
    require(firstHash != LabelingProject::hashAsset(gltf, &error), "external animation contributes to fingerprint");
    QFile::remove(buffer);
    require(LabelingProject::hashAsset(gltf, &error).isEmpty(), "missing external dependency rejected");
    std::cout << "Project JSON tests passed\n";
}
