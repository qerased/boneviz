#include "SkeletonImporter.h"
#include "LabelingProject.h"
#include "SkeletonAnalysis.h"
#include "SkeletonAnalysisConfig.h"
#include "labeling/algorithms/DiagnosticSemanticLabelingAlgorithm.h"
#include "labeling/algorithms/NameHeuristicLabelingAlgorithm.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSysInfo>
#include <QTextStream>

namespace {
QJsonObject configuration()
{
    using namespace SkeletonAnalysisConfig;
    QJsonObject result;
#define PARAM(name) result.insert(QStringLiteral(#name), name)
    PARAM(defaultMotionSampleCount);
    PARAM(centerlineMinScore);
    PARAM(centerlineCandidateRatio);
    PARAM(centerlineTerminalPenalty);
    PARAM(reliableSymmetryConfidence);
    PARAM(symmetryCenterEpsilonDiagonalFactor);
    PARAM(pairMinConfidence);
    PARAM(groundHeightPercentile);
    PARAM(contactHeightChainLengthFactor);
    PARAM(contactVelocityChainLengthFactor);
    PARAM(projectionConflictThreshold);
    PARAM(projectionConflictConfidenceThreshold);
    PARAM(projectionMinConfidence);
    PARAM(projectionMinTopGap);
    PARAM(staticProjectionMinConfidence);
#undef PARAM
    return result;
}

QJsonObject analyzeFile(const QString& path, const QString& algorithm, int clip,
                        bool clipSpecified, bool staticOnly)
{
    QJsonObject row{{"file", QFileInfo(path).absoluteFilePath()}, {"status", "error"}};
    QString error;
    const auto fingerprint = LabelingProject::hashAsset(path, &error);
    if (fingerprint.isEmpty()) {
        row["error"] = error;
        return row;
    }
    row["sha256"] = QString::fromLatin1(fingerprint);
    row["fingerprint_scope"] = "main file and declared local glTF/GLB buffers/images";
    QElapsedTimer timer;
    timer.start();
    SkeletonImporter importer;
    auto loaded = importer.loadFromFile(path);
    row["import_ms"] = timer.nsecsElapsed() / 1e6;
    if (!loaded) {
        row["error"] = importer.lastError();
        return row;
    }
    Skeleton& skeleton = *loaded;
    const int clipCount = static_cast<int>(skeleton.animations.size());
    row["source_clips"] = clipCount;
    if (!staticOnly && clipSpecified && clip >= clipCount) {
        row["error"] = "Requested clip does not exist";
        return row;
    }
    if (staticOnly) {
        skeleton.animations.clear();
    } else if (clipCount > 0) {
        // The legacy classifier reads clip zero. Give it only the selected clip.
        auto selected = skeleton.animations[static_cast<size_t>(clip)];
        skeleton.animations = {std::move(selected)};
    }
    row["selected_clip"] = skeleton.animations.empty() ? QJsonValue() : QJsonValue(clip);
    timer.restart();
    SkeletonLabeling labels = algorithm == "name"
        ? NameHeuristicLabelingAlgorithm().label(skeleton)
        : DiagnosticSemanticLabelingAlgorithm().label(skeleton);
    row["labeling_ms"] = timer.nsecsElapsed() / 1e6;
    timer.restart();
    const auto chains = SkeletonAnalysis::decomposeChains(skeleton);
    const auto motion = SkeletonAnalysis::sampleMotion(skeleton, 0, SkeletonAnalysisConfig::defaultMotionSampleCount);
    const auto features = SkeletonAnalysis::computeChainMotionFeatures(chains, motion);
    row["diagnostic_ms"] = timer.nsecsElapsed() / 1e6;
    QJsonArray labelRows;
    QJsonObject counts;
    int unknown = 0;
    for (const auto& joint : skeleton.joints) {
        const auto category = labels.categoryForJoint(joint.id);
        const auto name = boneCategoryName(category);
        counts[name] = counts[name].toInt() + 1;
        unknown += category == BoneCategory::Unknown;
        labelRows.append(QJsonObject{{"id", joint.id}, {"name", QString::fromStdString(joint.name)},
                                    {"parent", joint.parentId}, {"category", name}});
    }
    QJsonArray chainRows;
    for (const auto& chain : chains) {
        QJsonObject item{{"id", chain.id}, {"length", chain.length}, {"bones", chain.boneCount},
                         {"side", skeletonSideName(chain.side)}, {"pair", chain.pairId},
                         {"static_role", chainStaticRoleName(chain.staticTopRole)},
                         {"static_score", chain.staticConfidence}};
        for (const auto& feature : features) {
            if (feature.chainId == chain.id) {
                item["final_role"] = chainFinalRoleName(feature.finalTopRole);
                item["final_score"] = feature.finalConfidence;
                item["contact_ratio"] = feature.contactRatio;
                break;
            }
        }
        chainRows.append(item);
    }
    row["status"] = "ok";
    row["joints"] = static_cast<int>(skeleton.joints.size());
    row["chains"] = chainRows;
    row["labels"] = labelRows;
    row["category_counts"] = counts;
    row["coverage"] = skeleton.joints.empty() ? 0.0 : 1.0 - double(unknown) / skeleton.joints.size();
    row["accuracy"] = QJsonValue();
    row["root_displacement"] = motion.rootDisplacement;
    row["motion_samples"] = motion.sampleCount;
    row["warnings"] = QJsonArray{
        "Legacy heuristic labels; no ground truth or calibrated probabilities.",
        "Importer uses scene nodes, not verified anatomical/deform bones; scale/helper animation limitations remain.",
        "Symmetry is axis-aligned; ground assumes Y-up; units and provenance need manual verification."};
    return row;
}
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName("boneviz_report");
    QCoreApplication::setApplicationVersion("0.2.0");
    QCommandLineParser parser;
    parser.setApplicationDescription("Headless legacy-baseline inventory. Coverage is not accuracy.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({{"o", "output"}, "Write JSON atomically instead of stdout.", "file"});
    parser.addOption({"samples", "Motion samples (2..10000).", "count", "60"});
    parser.addOption({"clip", "Zero-based source animation index.", "index", "0"});
    parser.addOption({"static", "Ignore motion for the static baseline."});
    parser.addOption({"algorithm", "diagnostic or name.", "id", "diagnostic"});
    parser.addPositionalArgument("inputs", "Files or directories (FBX files in a directory).", "inputs...");
    if (!parser.parse(app.arguments())) {
        QTextStream(stderr) << parser.errorText() << '\n';
        return 2;
    }
    if (parser.isSet("help")) parser.showHelp();
    if (parser.isSet("version")) parser.showVersion();
    bool samplesOk = false, clipOk = false;
    const int samples = parser.value("samples").toInt(&samplesOk);
    const int clip = parser.value("clip").toInt(&clipOk);
    const QString algorithm = parser.value("algorithm");
    if (!samplesOk || samples < 2 || samples > 10000 || !clipOk || clip < 0 ||
        (algorithm != "diagnostic" && algorithm != "name") || parser.positionalArguments().isEmpty() ||
        (parser.isSet("static") && parser.isSet("clip"))) {
        QTextStream(stderr) << "Invalid configuration; use --help.\n";
        return 2;
    }
    SkeletonAnalysisConfig::defaultMotionSampleCount = samples;
    QStringList paths;
    for (const auto& input : parser.positionalArguments()) {
        if (QFileInfo(input).isDir()) {
            const auto entries = QDir(input).entryInfoList({"*.fbx", "*.FBX"}, QDir::Files, QDir::Name);
            if (entries.empty()) {
                QTextStream(stderr) << "No FBX inputs in directory: " << input << '\n';
                return 2;
            }
            for (const auto& entry : entries) paths.append(entry.absoluteFilePath());
        } else {
            paths.append(input);
        }
    }
    if (parser.isSet("output")) {
        const QFileInfo output(parser.value("output"));
        for (const auto& path : paths) {
            QString error;
            auto sources = LabelingProject::assetFiles(path, &error);
            if (!error.isEmpty() && QFileInfo::exists(path)) {
                QTextStream(stderr) << "Cannot safely determine source dependencies: " << error
                                    << ". Use stdout for an error report.\n";
                return 2;
            }
            sources.append(path); // Also protect unreadable/malformed primary inputs.
            for (const auto& source : sources) {
                const QFileInfo input(source);
                if (output.absoluteFilePath() == input.absoluteFilePath() ||
                    (!output.canonicalFilePath().isEmpty() && output.canonicalFilePath() == input.canonicalFilePath())) {
                    QTextStream(stderr) << "Report output must differ from every source asset and dependency.\n";
                    return 2;
                }
            }
        }
    }
    QJsonArray rows;
    int failed = 0;
    for (const auto& path : paths) {
        auto row = analyzeFile(path, algorithm, clip, parser.isSet("clip"), parser.isSet("static"));
        failed += row["status"].toString() != "ok";
        rows.append(row);
    }
    const QJsonObject report{{"schema_version", 1}, {"software", "BoneViz 0.2.0"},
        {"algorithm", algorithm}, {"config", configuration()}, {"qt", qVersion()},
        {"cpu_arch", QSysInfo::currentCpuArchitecture()}, {"sampling", "clamp"},
        {"source_revision", BONEVIZ_SOURCE_REVISION},
        {"source_tree_sha256", BONEVIZ_SOURCE_TREE_SHA256},
        {"failed_files", failed}, {"files", rows}};
    const auto data = QJsonDocument(report).toJson();
    if (parser.isSet("output")) {
        QSaveFile output(parser.value("output"));
        if (!output.open(QIODevice::WriteOnly) || output.write(data) != data.size() || !output.commit()) {
            QTextStream(stderr) << "Cannot save report: " << output.errorString() << '\n';
            return 2;
        }
    } else {
        QTextStream(stdout) << data;
    }
    return failed ? 1 : 0;
}
