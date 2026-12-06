#include "MainWindow.h"

#include "SkeletonDiagnostics.h"
#include "SkeletonAnalysisConfig.h"
#include "SkeletonColors.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QCheckBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QUndoCommand>
#include <QUndoStack>
#include <QStyle>
#include <functional>
#include <QAction>
#include <QActionGroup>
#include <QCoreApplication>
#include <QDockWidget>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>

#include <algorithm>
#include <vector>

namespace {
class OverrideCommand : public QUndoCommand {
public:
    OverrideCommand(std::function<void(std::optional<BoneCategory>)> apply,
                    std::optional<BoneCategory> before, std::optional<BoneCategory> after,
                    const QString& text)
        : m_apply(std::move(apply)), m_before(before), m_after(after) { setText(text); }
    void undo() override { m_apply(m_before); }
    void redo() override { m_apply(m_after); }
private:
    std::function<void(std::optional<BoneCategory>)> m_apply;
    std::optional<BoneCategory> m_before, m_after;
};

QJsonObject currentAnalysisConfig()
{
    using namespace SkeletonAnalysisConfig;
    return {
        {"motionSampleCount", defaultMotionSampleCount},
        {"centerlineMinScore", centerlineMinScore},
        {"centerlineCandidateRatio", centerlineCandidateRatio},
        {"centerlineTerminalPenalty", centerlineTerminalPenalty},
        {"reliableSymmetryConfidence", reliableSymmetryConfidence},
        {"symmetryCenterEpsilonDiagonalFactor", symmetryCenterEpsilonDiagonalFactor},
        {"pairMinConfidence", pairMinConfidence},
        {"groundHeightPercentile", groundHeightPercentile},
        {"contactHeightChainLengthFactor", contactHeightChainLengthFactor},
        {"contactVelocityChainLengthFactor", contactVelocityChainLengthFactor},
        {"projectionConflictThreshold", projectionConflictThreshold},
        {"projectionConflictConfidenceThreshold", projectionConflictConfidenceThreshold},
        {"projectionMinConfidence", projectionMinConfidence},
        {"projectionMinTopGap", projectionMinTopGap},
        {"staticProjectionMinConfidence", staticProjectionMinConfidence}
    };
}

QString staticRoleProbabilitiesText(const ChainStaticRoleScores& scores)
{
    return QStringLiteral("centerline=%1 appendage=%2 terminal=%3 digits=%4 head=%5 tail=%6 accessory=%7 unknown=%8")
        .arg(scores.centerline, 0, 'f', 2)
        .arg(scores.appendage, 0, 'f', 2)
        .arg(scores.terminalEffector, 0, 'f', 2)
        .arg(scores.digitGroup, 0, 'f', 2)
        .arg(scores.headCandidate, 0, 'f', 2)
        .arg(scores.tailCandidate, 0, 'f', 2)
        .arg(scores.accessory, 0, 'f', 2)
        .arg(scores.unknown, 0, 'f', 2);
}

QString motionRoleProbabilitiesText(const ChainMotionRoleScores& scores)
{
    return QStringLiteral("support=%1 manipulator=%2 propulsor=%3 tail=%4 sensor=%5 passive=%6 helper=%7 unknown=%8")
        .arg(scores.supportLimb, 0, 'f', 2)
        .arg(scores.manipulator, 0, 'f', 2)
        .arg(scores.propulsor, 0, 'f', 2)
        .arg(scores.balanceTail, 0, 'f', 2)
        .arg(scores.sensorHead, 0, 'f', 2)
        .arg(scores.passiveSecondary, 0, 'f', 2)
        .arg(scores.controlHelper, 0, 'f', 2)
        .arg(scores.unknown, 0, 'f', 2);
}

QString finalRoleProbabilitiesText(const ChainFinalRoleScores& scores)
{
    return QStringLiteral("centerline=%1 support=%2 manipulator=%3 propulsor=%4 tail=%5 sensor=%6 passive=%7 helper=%8 terminal=%9 accessory=%10 unknown=%11")
        .arg(scores.centerline, 0, 'f', 2)
        .arg(scores.supportLimb, 0, 'f', 2)
        .arg(scores.manipulator, 0, 'f', 2)
        .arg(scores.propulsor, 0, 'f', 2)
        .arg(scores.balanceTail, 0, 'f', 2)
        .arg(scores.sensorHead, 0, 'f', 2)
        .arg(scores.passiveSecondary, 0, 'f', 2)
        .arg(scores.controlHelper, 0, 'f', 2)
        .arg(scores.terminalEffector, 0, 'f', 2)
        .arg(scores.accessory, 0, 'f', 2)
        .arg(scores.unknown, 0, 'f', 2);
}
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    auto* workspace = new QWidget(this);
    auto* layout = new QVBoxLayout(workspace);
    layout->setContentsMargins(12, 12, 12, 12);
    m_summary = new QLabel(QStringLiteral("Загрузите скелет, чтобы начать разметку"), workspace);
    m_summary->setObjectName(QStringLiteral("summary"));
    m_summary->setWordWrap(true);
    layout->addWidget(m_summary);
    m_viewport = new SkeletonViewport(workspace);
    layout->addWidget(m_viewport, 1);
    auto* hint = new QLabel(QStringLiteral("Выберите сустав в списке или на 2D-схеме • Мышь в 3D управляет камерой"), workspace);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    setCentralWidget(workspace);
    m_undoStack = new QUndoStack(this);
    connect(m_undoStack, &QUndoStack::cleanChanged, this, [this] { updateDocumentState(); });

    m_planarWidget = new PlanarSkeletonWidget(this);
    m_planarWidget->setWindowFlag(Qt::Window, true);
    connect(m_planarWidget, &PlanarSkeletonWidget::jointSelected, this, &MainWindow::selectJointById);

    m_legendWidget = new SkeletonLegendWidget(this);
    m_legendWidget->setWindowFlag(Qt::Window, true);

    m_analysisSettingsWidget = new AnalysisSettingsWidget(this);
    m_analysisSettingsWidget->setWindowFlag(Qt::Window, true);
    connect(m_analysisSettingsWidget,
            &AnalysisSettingsWidget::recalculateRequested,
            this,
            &MainWindow::recalculateAnalysis);

    m_animationTimer = new QTimer(this);
    m_animationTimer->setInterval(33);
    connect(m_animationTimer, &QTimer::timeout, this, &MainWindow::advanceAnimation);

    m_jointModel = new SkeletonTreeModel(this);
    m_labelingAlgorithms = SkeletonLabelingRegistry::createAlgorithms();
    // Only implemented methods belong in the working UI.
    std::erase_if(m_labelingAlgorithms, [](const auto& algorithm) {
        return algorithm->id() != QStringLiteral("diagnostic-semantic") &&
               algorithm->id() != QStringLiteral("name-heuristic");
    });
    for (size_t i = 0; i < m_labelingAlgorithms.size(); ++i)
        if (m_labelingAlgorithms[i]->id() == QStringLiteral("diagnostic-semantic"))
            m_labelingAlgorithmIndex = static_cast<int>(i);

    createActions();
    createDock();

    applyUiStyle();
    resize(1280, 800);
    updateDocumentState();
}

void MainWindow::openSkeleton()
{
    const QString path = QFileDialog::getOpenFileName(this,
                                                      QStringLiteral("Open Skeleton"),
                                                      QString(),
                                                      QStringLiteral("Skeleton files (*.fbx *.gltf *.glb);;All files (*.*)"));
    if (path.isEmpty()) {
        return;
    }

    loadSkeletonFromFile(path);
}

void MainWindow::setHighlightLeaves(bool enabled)
{
    m_viewport->setHighlightLeaves(enabled);
    m_planarWidget->setHighlightLeaves(enabled);
    m_legendWidget->setHighlightLeaves(enabled);
}

void MainWindow::setHighlightChains(bool enabled)
{
    m_highlightChains = enabled;
    updateChains();
}

void MainWindow::setShowAxes(bool enabled)
{
    m_viewport->setShowAxes(enabled);
}

bool MainWindow::loadSkeletonFromFile(const QString& path)
{
    QString error;
    const auto hash = LabelingProject::hashAsset(path, &error);
    if (hash.isEmpty()) { QMessageBox::critical(this, tr("Ошибка загрузки"), error); return false; }
    SkeletonImporter importer;
    auto skeleton = importer.loadFromFile(path);
    if (!skeleton) { QMessageBox::critical(this, tr("Ошибка загрузки"), importer.lastError()); return false; }
    if (!maybeSave()) return false;
    m_undoStack->clear();
    m_project = {};
    m_project.assetPath = QFileInfo(path).absoluteFilePath();
    m_project.assetSha256 = hash;
    m_project.jointPaths = LabelingProject::pathsForSkeleton(*skeleton);
    for (const auto& joint : skeleton->joints) m_project.parentIds.push_back(joint.parentId);
    m_projectPath.clear();
    adoptSkeleton(std::make_shared<Skeleton>(std::move(*skeleton)));
    updateLabeling();
    statusBar()->showMessage(tr("Скелет загружен и предварительно размечен. Проверьте категории."), 6000);
    return true;
}

void MainWindow::adoptSkeleton(std::shared_ptr<Skeleton> skeleton)
{
    m_animationTimer->stop();
    m_animationTimeOffset = 0.0;
    m_animationIndex = 0;
    m_selectedJointId = -1;
    m_selectedChainId = -1;
    m_skeleton = std::move(skeleton);
    m_jointModel->setSkeleton(m_skeleton);
    m_viewport->setSkeleton(m_skeleton);
    m_planarWidget->setSkeleton(m_skeleton);
    m_viewport->clearCenterJoint();
    m_centerJointId = -1;
    m_resetCenterAction->setEnabled(false);
    m_setCenterAction->setEnabled(false);
    m_jointSearch->clear();
    m_unknownOnly->setChecked(false);
    updateChains();
    updateDiagnostics();
    updateAnimationActions();
}

void MainWindow::setSelectedJointAsCenter()
{
    if (m_selectedJointId < 0) {
        return;
    }

    m_viewport->setCenterJoint(m_selectedJointId);
    m_centerJointId = m_selectedJointId;
    m_resetCenterAction->setEnabled(true);
    statusBar()->showMessage(QStringLiteral("Joint %1 is now at origin").arg(m_selectedJointId), 3000);
}

void MainWindow::resetCenterJoint()
{
    m_viewport->clearCenterJoint();
    m_centerJointId = -1;
    m_resetCenterAction->setEnabled(false);
    statusBar()->showMessage(QStringLiteral("Origin reset to imported coordinates"), 3000);
}

void MainWindow::resetView()
{
    m_viewport->resetCamera();
}

void MainWindow::showPlanarSkeleton()
{
    m_planarWidget->show();
    m_planarWidget->raise();
    m_planarWidget->activateWindow();
}

void MainWindow::showColorLegend()
{
    m_legendWidget->show();
    m_legendWidget->raise();
    m_legendWidget->activateWindow();
}

void MainWindow::showAnalysisSettings()
{
    m_analysisSettingsWidget->show();
    m_analysisSettingsWidget->raise();
    m_analysisSettingsWidget->activateWindow();
}

void MainWindow::recalculateAnalysis()
{
    updateChains();
    updateDiagnostics();
    updateLabeling();
    statusBar()->showMessage(QStringLiteral("Analysis recalculated"), 3000);
}

void MainWindow::applyLabelingAlgorithm(int algorithmIndex)
{
    if (algorithmIndex < 0 || algorithmIndex >= static_cast<int>(m_labelingAlgorithms.size())) {
        return;
    }

    m_labelingAlgorithmIndex = algorithmIndex;
    updateLabeling();

    if (m_skeleton) {
        statusBar()->showMessage(QStringLiteral("Labeling: %1").arg(m_labelingAlgorithms[static_cast<size_t>(algorithmIndex)]->name()), 3000);
    }
}

void MainWindow::playAnimation()
{
    if (!m_skeleton || !m_skeleton->hasAnimations()) {
        return;
    }

    if (!m_animationTimer->isActive()) {
        m_animationClock.restart();
        m_animationTimer->start();
    }
    updateAnimationActions();
}

void MainWindow::stopAnimation()
{
    if (m_animationTimer && m_animationTimer->isActive()) {
        m_animationTimer->stop();
    }
    m_animationTimeOffset = 0.0;
    if (m_skeleton) {
        m_skeleton->resetPose();
        m_viewport->update();
        m_planarWidget->refreshLayout();
    }
    updateAnimationActions();
}

void MainWindow::advanceAnimation()
{
    if (!m_skeleton || !m_skeleton->hasAnimations()) {
        stopAnimation();
        return;
    }

    const double elapsedSeconds = static_cast<double>(m_animationClock.elapsed()) / 1000.0;
    const double time = m_animationTimeOffset + elapsedSeconds;
    m_skeleton->applyAnimation(m_animationIndex, time);
    m_viewport->update();
    if (m_planarWidget->isVisible()) {
        m_planarWidget->refreshLayout();
    }
}

void MainWindow::updateSelectedJoint(const QModelIndex& current)
{
    selectJointById(m_jointModel->jointIdAtRow(current.row()));
}

void MainWindow::updateSelectedChain(int row, int)
{
    if (row < 0 || row >= static_cast<int>(m_chains.size())) {
        m_selectedChainId = -1;
        updateChains();
        return;
    }

    m_selectedChainId = m_chains[static_cast<size_t>(row)].id;
    updateChains();
}

void MainWindow::selectJointById(int jointId)
{
    if (!m_skeleton || jointId < 0 || jointId >= static_cast<int>(m_skeleton->joints.size())) {
        jointId = -1;
    }

    if (m_selectedJointId == jointId &&
        (jointId < 0 || !m_jointView || m_jointView->currentIndex().row() == jointId)) {
        return;
    }

    m_selectedJointId = jointId;
    m_viewport->setSelectedJoint(m_selectedJointId);
    m_planarWidget->setSelectedJoint(m_selectedJointId);
    m_setCenterAction->setEnabled(m_selectedJointId >= 0);
    refreshEditor();

    if (!m_jointView) {
        return;
    }

    if (m_selectedJointId < 0) {
        m_jointView->clearSelection();
        m_jointView->setCurrentIndex({});
        return;
    }

    const QModelIndex index = m_jointModel->index(m_selectedJointId, 0);
    if (index.isValid() && m_jointView->currentIndex() != index) {
        m_jointView->setCurrentIndex(index);
        m_jointView->selectRow(m_selectedJointId);
    }
}

void MainWindow::updateLabeling()
{
    if (!m_skeleton || m_labelingAlgorithmIndex < 0 ||
        m_labelingAlgorithmIndex >= static_cast<int>(m_labelingAlgorithms.size())) return;
    // The automatic snapshot is separate from edits and their undo history.
    auto& algorithm = m_labelingAlgorithms[static_cast<size_t>(m_labelingAlgorithmIndex)];
    m_project.automatic = algorithm->label(*m_skeleton);
    m_project.algorithmId = algorithm->id();
    m_project.algorithmVersion = QStringLiteral("1");
    m_project.algorithmConfig = currentAnalysisConfig();
    m_project.clipIndex = m_skeleton->hasAnimations() ? 0 : -1;
    m_analysisDirty = true;
    publishLabels();
}

void MainWindow::publishLabels()
{
    m_labeling = std::make_shared<SkeletonLabeling>(m_project.effectiveLabels());
    m_jointModel->setLabeling(m_labeling);
    m_jointModel->setManualOverrides(m_project.overrides);
    m_viewport->setLabeling(m_labeling);
    m_planarWidget->setLabeling(m_labeling);
    m_legendWidget->setLabelingEnabled(isLabelingEnabled());
    refreshEditor();
    filterJoints();
    updateDocumentState();
}

bool MainWindow::isLabelingEnabled() const
{
    return m_skeleton && m_labeling;
}

void MainWindow::updateAnimationActions()
{
    const bool hasAnimation = m_skeleton && m_skeleton->hasAnimations();
    if (m_playAnimationAction) {
        m_playAnimationAction->setEnabled(hasAnimation && !m_animationTimer->isActive());
    }
    if (m_stopAnimationAction) {
        m_stopAnimationAction->setEnabled(hasAnimation && m_animationTimer->isActive());
    }
}

void MainWindow::updateDiagnostics()
{
    if (!m_diagnosticsView) {
        return;
    }

    if (!m_skeleton) {
        m_diagnosticsView->setPlainText(QStringLiteral("No skeleton loaded."));
        return;
    }

    m_diagnosticsView->setPlainText(SkeletonDiagnostics::analyze(*m_skeleton).toText());
}

void MainWindow::updateChains()
{
    if (!m_skeleton) {
        m_chains.clear();
        m_selectedChainId = -1;
        if (m_chainView) {
            m_chainView->setRowCount(0);
        }
        if (m_viewport) {
            m_viewport->setChainHighlights({}, {}, -1);
        }
        return;
    }

    const int previousSelectedChainId = m_selectedChainId;
    m_chains = SkeletonAnalysis::decomposeChains(*m_skeleton);
    m_chainMotionFeatures = SkeletonAnalysis::computeChainMotionFeatures(
        m_chains,
        SkeletonAnalysis::sampleMotion(*m_skeleton, m_animationIndex, SkeletonAnalysisConfig::defaultMotionSampleCount));
    const auto selectedIt = std::find_if(m_chains.begin(), m_chains.end(), [previousSelectedChainId](const auto& chain) {
        return chain.id == previousSelectedChainId;
    });
    m_selectedChainId = selectedIt == m_chains.end() ? -1 : previousSelectedChainId;

    std::vector<int> chainIdByChildJoint(m_skeleton->joints.size(), -1);
    std::vector<int> selectedChainJointIds;
    for (const auto& chain : m_chains) {
        for (size_t i = 1; i < chain.jointIds.size(); ++i) {
            const int childJointId = chain.jointIds[i];
            if (childJointId >= 0 && childJointId < static_cast<int>(chainIdByChildJoint.size())) {
                chainIdByChildJoint[static_cast<size_t>(childJointId)] = chain.id;
            }
        }

        if (chain.id == m_selectedChainId) {
            selectedChainJointIds = chain.jointIds;
        }
    }
    if (m_highlightChains) {
        m_viewport->setChainHighlights(std::move(chainIdByChildJoint), std::move(selectedChainJointIds), m_selectedChainId);
    } else {
        m_viewport->setChainHighlights({}, {}, -1);
    }

    if (!m_chainView) {
        return;
    }

    m_chainView->blockSignals(true);
    m_chainView->setRowCount(static_cast<int>(m_chains.size()));
    for (int row = 0; row < static_cast<int>(m_chains.size()); ++row) {
        const auto& chain = m_chains[static_cast<size_t>(row)];
        const QString terminal = chain.isTerminal ? QStringLiteral("yes") : QStringLiteral("no");
        const QString centerline = chain.isCenterlineCandidate ? QStringLiteral("yes") : QStringLiteral("no");
        const QString pairId = chain.pairId >= 0 ? QString::number(chain.pairId) : QStringLiteral("-");
        const QString joints = QStringLiteral("%1 -> %2").arg(chain.startJointId).arg(chain.endJointId);
        const ChainMotionFeatures motionFeatures = row < static_cast<int>(m_chainMotionFeatures.size())
            ? m_chainMotionFeatures[static_cast<size_t>(row)]
            : ChainMotionFeatures {};

        const QStringList values = {
            QString::number(chain.id),
            joints,
            QString::number(chain.boneCount),
            QString::number(chain.length, 'f', 3),
            terminal,
            QString::fromLatin1(skeletonSideName(chain.side)),
            pairId,
            QString::number(chain.pairConfidence, 'f', 2),
            centerline,
            QString::number(chain.centerlineScore, 'f', 3),
            QString::fromLatin1(chainStaticRoleName(chain.staticTopRole)),
            QString::number(chain.staticConfidence, 'f', 2),
            QString::fromLatin1(chainStaticRoleName(chain.staticSecondRole)),
            QString::number(chain.staticSecondConfidence, 'f', 2),
            staticRoleProbabilitiesText(chain.staticRoleScores),
            QString::number(motionFeatures.endpointAmplitude, 'f', 3),
            QString::number(motionFeatures.endpointPathLength, 'f', 3),
            QString::number(motionFeatures.meanEndpointVelocity, 'f', 3),
            QString::number(motionFeatures.angularRangeDegrees, 'f', 1),
            QString::number(motionFeatures.contactRatio, 'f', 2),
            QString::number(motionFeatures.contactDurationSeconds, 'f', 3),
            QString::number(motionFeatures.contactSegments),
            motionFeatures.firstContactPhase >= 0.0f
                ? QString::number(motionFeatures.firstContactPhase, 'f', 2)
                : QStringLiteral("-"),
            QString::fromLatin1(chainMotionRoleName(motionFeatures.motionTopRole)),
            QString::number(motionFeatures.motionConfidence, 'f', 2),
            QString::fromLatin1(chainMotionRoleName(motionFeatures.motionSecondRole)),
            QString::number(motionFeatures.motionSecondConfidence, 'f', 2),
            motionRoleProbabilitiesText(motionFeatures.motionRoleScores),
            QString::fromLatin1(chainFinalRoleName(motionFeatures.finalTopRole)),
            QString::number(motionFeatures.finalConfidence, 'f', 2),
            QString::fromLatin1(chainFinalRoleName(motionFeatures.finalSecondRole)),
            QString::number(motionFeatures.finalSecondConfidence, 'f', 2),
            QString::number(motionFeatures.finalTopGap, 'f', 2),
            QString::number(motionFeatures.evidenceConflict, 'f', 2),
            finalRoleProbabilitiesText(motionFeatures.finalRoleScores),
            QString::number(chain.subtreeSize),
            QString::number(chain.distanceToRoot),
            QStringLiteral("(%1, %2, %3)")
                .arg(chain.meanDirection.x(), 0, 'f', 2)
                .arg(chain.meanDirection.y(), 0, 'f', 2)
                .arg(chain.meanDirection.z(), 0, 'f', 2),
        };

        for (int column = 0; column < values.size(); ++column) {
            auto* item = new QTableWidgetItem(values[column]);
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            m_chainView->setItem(row, column, item);
        }
    }
    m_chainView->blockSignals(false);

    if (m_selectedChainId >= 0) {
        const int selectedRow = static_cast<int>(std::distance(m_chains.begin(), selectedIt));
        m_chainView->selectRow(selectedRow);
    } else {
        m_chainView->clearSelection();
    }
}

QString MainWindow::defaultSkeletonsDir() const
{
    const QStringList candidates = {
        QDir::current().absoluteFilePath(QStringLiteral("skeletons")),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("skeletons")),
        QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("../skeletons")),
    };

    for (const auto& candidate : candidates) {
        if (QDir(candidate).exists()) {
            return QDir(candidate).absolutePath();
        }
    }

    return QDir::current().absoluteFilePath(QStringLiteral("skeletons"));
}

void MainWindow::refreshDefaultSkeletonMenu()
{
    if (!m_defaultSkeletonMenu) {
        return;
    }

    m_defaultSkeletonMenu->clear();

    QDir dir(defaultSkeletonsDir());
    const QStringList filters = {
        QStringLiteral("*.fbx"),
        QStringLiteral("*.gltf"),
        QStringLiteral("*.glb"),
    };
    const QFileInfoList files = dir.entryInfoList(filters, QDir::Files | QDir::Readable, QDir::Name);

    if (files.empty()) {
        auto* emptyAction = m_defaultSkeletonMenu->addAction(QStringLiteral("No skeletons found"));
        emptyAction->setEnabled(false);
        return;
    }

    for (const auto& file : files) {
        auto* action = m_defaultSkeletonMenu->addAction(file.fileName());
        connect(action, &QAction::triggered, this, [this, path = file.absoluteFilePath()] {
            loadSkeletonFromFile(path);
        });
    }
}

void MainWindow::openProject()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Открыть разметку"), {}, tr("BoneViz JSON (*.json)"));
    if (path.isEmpty()) return;
    loadProjectFromFile(path);
}

bool MainWindow::openFile(const QString& path)
{
    return QFileInfo(path).suffix().compare(QStringLiteral("json"), Qt::CaseInsensitive) == 0
        ? loadProjectFromFile(path) : loadSkeletonFromFile(path);
}

bool MainWindow::loadProjectFromFile(const QString& path)
{
    QString error;
    auto project = LabelingProject::load(path, &error);
    if (!project) { QMessageBox::critical(this, tr("Не удалось открыть разметку"), error); return false; }
    if (project->clipIndex > 0) {
        QMessageBox::critical(this, tr("Неподдерживаемый клип"), tr("В этой версии разметка и просмотр поддерживают только первый клип."));
        return false;
    }
    SkeletonImporter importer;
    auto skeleton = importer.loadFromFile(project->assetPath);
    if (!skeleton) { QMessageBox::critical(this, tr("Не удалось открыть исходный скелет"), importer.lastError()); return false; }
    if (!project->matchesSkeleton(*skeleton, &error)) {
        QMessageBox::critical(this, tr("Разметка не соответствует скелету"), error); return false;
    }
    // Complete validation first. A failed open never discards the current work.
    if (!maybeSave()) return false;
    project = LabelingProject::load(path, &error);
    if (!project) {
        QMessageBox::critical(this, tr("Разметка изменилась во время открытия"), error);
        return false;
    }
    if (project->clipIndex > 0) {
        QMessageBox::critical(this, tr("Неподдерживаемый клип"), tr("В этой версии разметка и просмотр поддерживают только первый клип."));
        return false;
    }
    // Saving may have overwritten the requested JSON with another project's
    // asset. Re-import that exact asset: equal hierarchy does not imply equal
    // geometry, rest transforms or animation data.
    skeleton = importer.loadFromFile(project->assetPath);
    if (!skeleton) {
        QMessageBox::critical(this, tr("Не удалось открыть исходный скелет"), importer.lastError());
        return false;
    }
    if (!project->matchesSkeleton(*skeleton, &error)) {
        QMessageBox::critical(this, tr("Разметка не соответствует скелету"), error);
        return false;
    }
    m_undoStack->clear();
    m_project = std::move(*project);
    m_projectPath = path;
    m_analysisDirty = false;
    adoptSkeleton(std::make_shared<Skeleton>(std::move(*skeleton)));
    for (int i = 0; i < static_cast<int>(m_labelingAlgorithms.size()); ++i) {
        if (m_labelingAlgorithms[i]->id() == m_project.algorithmId) {
            m_labelingAlgorithmIndex = i;
            break;
        }
    }
    for (auto* action : m_labelingActionGroup->actions()) {
        const QSignalBlocker blocker(action);
        action->setChecked(action->data().toInt() == m_labelingAlgorithmIndex);
    }
    // Display the saved snapshot, never silently recompute it on open.
    publishLabels();
    m_undoStack->setClean();
    statusBar()->showMessage(tr("Разметка восстановлена. Пересчёт использует текущие параметры анализа; ручные правки сохранятся."), 10000);
    return true;
}

bool MainWindow::saveProject(bool saveAs)
{
    if (!m_skeleton) return false;
    QString path = m_projectPath;
    if (saveAs || path.isEmpty()) {
        const QString suggested = path.isEmpty()
            ? QFileInfo(m_project.assetPath).absolutePath() + QLatin1Char('/') + QFileInfo(m_project.assetPath).completeBaseName() + QStringLiteral(".boneviz.json")
            : path;
        path = QFileDialog::getSaveFileName(this, tr("Сохранить разметку"), suggested, tr("BoneViz JSON (*.json)"));
        if (path.isEmpty()) return false;
        if (!path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) path += QStringLiteral(".json");
    }
    QString error;
    if (!m_project.save(path, &error)) { QMessageBox::critical(this, tr("Разметка не сохранена"), error); return false; }
    m_projectPath = path;
    m_analysisDirty = false;
    m_undoStack->setClean();
    updateDocumentState();
    statusBar()->showMessage(tr("Разметка сохранена: %1").arg(QFileInfo(path).fileName()), 5000);
    return true;
}

bool MainWindow::maybeSave()
{
    if (!isWindowModified()) return true;
    const auto answer = QMessageBox::warning(this, tr("Несохранённая разметка"),
        tr("Сохранить изменения разметки перед продолжением?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Cancel) return false;
    return answer != QMessageBox::Save || saveProject();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (maybeSave()) event->accept(); else event->ignore();
}

void MainWindow::refreshEditor()
{
    if (!m_categoryCombo) return;
    const bool selected = m_skeleton && m_labeling && m_selectedJointId >= 0 &&
        m_selectedJointId < static_cast<int>(m_skeleton->joints.size());
    m_categoryCombo->setEnabled(selected);
    m_resetLabelButton->setEnabled(selected && m_project.overrides.count(m_selectedJointId));
    const QSignalBlocker blocker(m_categoryCombo);
    if (!selected) {
        m_categoryCombo->setCurrentIndex(-1);
        m_jointDetails->setText(tr("Выберите сустав в списке или на 2D-схеме."));
        return;
    }
    const auto category = m_labeling->categoryForJoint(m_selectedJointId);
    m_categoryCombo->setCurrentIndex(m_categoryCombo->findData(static_cast<int>(category)));
    const auto& joint = m_skeleton->joints[m_selectedJointId];
    const QString source = m_project.overrides.count(m_selectedJointId) ? tr("Ручная правка") : tr("Автоматическая метка");
    m_jointDetails->setText(QStringLiteral("%1\n%2 • %3\n%4: %5")
        .arg(QString::fromStdString(joint.name), source, boneCategoryName(category), tr("Авто"),
             boneCategoryName(m_project.automatic.categoryForJoint(m_selectedJointId))));
}

void MainWindow::editLabel(bool reset)
{
    if (!m_skeleton || !m_labeling || m_selectedJointId < 0) return;
    const int id = m_selectedJointId;
    const auto found = m_project.overrides.find(id);
    const std::optional<BoneCategory> before = found == m_project.overrides.end()
        ? std::nullopt : std::optional<BoneCategory>(found->second);
    const std::optional<BoneCategory> after = reset ? std::nullopt :
        std::optional<BoneCategory>(static_cast<BoneCategory>(m_categoryCombo->currentData().toInt()));
    if (before == after) return;
    m_undoStack->push(new OverrideCommand([this, id](std::optional<BoneCategory> value) {
        if (value) m_project.overrides[id] = *value; else m_project.overrides.erase(id);
        publishLabels();
    }, before, after, reset ? tr("Сброс ручной метки") : tr("Изменение категории")));
    updateDocumentState();
}

void MainWindow::filterJoints()
{
    if (!m_jointView || !m_jointSearch || !m_unknownOnly || !m_skeleton) return;
    for (int row = 0; row < m_jointModel->rowCount(); ++row) {
        const auto& joint = m_skeleton->joints[row];
        const bool nameMatches = QString::fromStdString(joint.name).contains(m_jointSearch->text(), Qt::CaseInsensitive);
        const bool categoryMatches = !m_unknownOnly->isChecked() || !m_labeling ||
            m_labeling->categoryForJoint(joint.id) == BoneCategory::Unknown;
        m_jointView->setRowHidden(row, !nameMatches || !categoryMatches);
    }
}

void MainWindow::updateDocumentState()
{
    const bool loaded = static_cast<bool>(m_skeleton);
    const bool dirty = loaded && (m_analysisDirty || !m_undoStack->isClean());
    setWindowModified(dirty);
    const QString title = !m_projectPath.isEmpty() ? QFileInfo(m_projectPath).fileName() :
        loaded ? QFileInfo(m_project.assetPath).fileName() : tr("Разметка скелетов");
    setWindowTitle(title + QStringLiteral("[*] — BoneViz"));
    if (m_saveAction) m_saveAction->setEnabled(loaded);
    if (m_saveAsAction) m_saveAsAction->setEnabled(loaded);
    if (m_autoLabelAction) m_autoLabelAction->setEnabled(loaded);
    if (!loaded || !m_summary) return;
    const int unknown = m_labeling ? static_cast<int>(std::count(m_labeling->categories.begin(), m_labeling->categories.end(), BoneCategory::Unknown)) : 0;
    const QString clip = m_skeleton->hasAnimations()
        ? tr("Анализ и просмотр: первый клип «%1» (1 из %2)")
              .arg(QString::fromStdString(m_skeleton->animations.front().name)).arg(m_skeleton->animations.size())
        : tr("Без анимации • анализ статической структуры");
    m_summary->setText(tr("%1 • %2 суставов • Unknown: %3 • Правок: %4\n%5\nКатегории legacy, предварительные • %6")
        .arg(QFileInfo(m_project.assetPath).fileName()).arg(m_skeleton->joints.size()).arg(unknown)
        .arg(m_project.overrides.size()).arg(clip, m_project.algorithmId));
    m_summary->setTextFormat(Qt::PlainText);
    m_summary->setToolTip(tr("Предварительные эвристические категории требуют ручной проверки. Пересчёт использует текущие параметры из меню Дополнительно."));
}
