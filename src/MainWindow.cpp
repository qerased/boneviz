#include "MainWindow.h"

#include "SkeletonDiagnostics.h"
#include "SkeletonAnalysisConfig.h"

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
    m_viewport = new SkeletonViewport(this);
    setCentralWidget(m_viewport);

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

    createActions();
    createDock();

    setWindowTitle(QStringLiteral("BoneViz"));
    resize(1200, 800);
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
    SkeletonImporter importer;
    auto skeleton = importer.loadFromFile(path);
    if (!skeleton) {
        QMessageBox::critical(this,
                              QStringLiteral("Could not open skeleton"),
                              importer.lastError());
        return false;
    }

    if (m_animationTimer->isActive()) {
        m_animationTimer->stop();
    }
    m_animationTimeOffset = 0.0;
    m_skeleton = std::make_shared<Skeleton>(std::move(*skeleton));
    m_animationIndex = 0;
    m_jointModel->setSkeleton(m_skeleton);
    m_viewport->setSkeleton(m_skeleton);
    m_planarWidget->setSkeleton(m_skeleton);
    updateChains();
    updateDiagnostics();
    updateLabeling();
    m_viewport->clearCenterJoint();
    selectJointById(-1);
    m_centerJointId = -1;
    m_resetCenterAction->setEnabled(false);
    updateAnimationActions();
    statusBar()->showMessage(QStringLiteral("Loaded %1 joints from %2")
                                 .arg(m_skeleton->joints.size())
                                 .arg(QFileInfo(path).fileName()),
                             5000);
    return true;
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

void MainWindow::deleteSelectedJoint()
{
    if (!m_skeleton || m_selectedJointId < 0) {
        return;
    }

    const std::vector<int> idsToDelete = m_skeleton->jointIdsForRemoval(m_selectedJointId);
    if (idsToDelete.empty()) {
        return;
    }

    const bool centerDeleted = m_centerJointId >= 0 &&
        std::find(idsToDelete.begin(), idsToDelete.end(), m_centerJointId) != idsToDelete.end();
    int remappedCenterJointId = m_centerJointId;
    if (m_centerJointId >= 0 && !centerDeleted) {
        remappedCenterJointId -= static_cast<int>(std::count_if(idsToDelete.begin(),
                                                                 idsToDelete.end(),
                                                                 [this](int jointId) {
                                                                     return jointId < m_centerJointId;
                                                                 }));
    }

    const int deletedCount = m_skeleton->removeJointSubtree(m_selectedJointId);

    m_jointModel->refresh();
    m_planarWidget->setSkeleton(m_skeleton);
    updateChains();
    updateDiagnostics();
    updateLabeling();
    updateAnimationActions();
    m_jointView->clearSelection();
    selectJointById(-1);

    if (centerDeleted) {
        m_centerJointId = -1;
        m_viewport->clearCenterJoint();
        m_resetCenterAction->setEnabled(false);
    } else if (remappedCenterJointId >= 0) {
        m_centerJointId = remappedCenterJointId;
        m_viewport->setCenterJoint(m_centerJointId);
    } else {
        m_viewport->resetCamera();
    }

    statusBar()->showMessage(QStringLiteral("Deleted %1 joint(s)").arg(deletedCount), 3000);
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
        updateLabeling();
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
    updateLabeling();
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
    m_deleteJointAction->setEnabled(m_selectedJointId >= 0);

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
    if (!m_skeleton ||
        m_labelingAlgorithmIndex < 0 ||
        m_labelingAlgorithmIndex >= static_cast<int>(m_labelingAlgorithms.size()) ||
        m_labelingAlgorithms[static_cast<size_t>(m_labelingAlgorithmIndex)]->id() == QStringLiteral("none")) {
        m_labeling.reset();
    } else {
        m_labeling = std::make_shared<SkeletonLabeling>(
            m_labelingAlgorithms[static_cast<size_t>(m_labelingAlgorithmIndex)]->label(*m_skeleton));
    }

    m_jointModel->setLabeling(m_labeling);
    m_viewport->setLabeling(m_labeling);
    m_planarWidget->setLabeling(m_labeling);
    m_legendWidget->setLabelingEnabled(isLabelingEnabled());
}

bool MainWindow::isLabelingEnabled() const
{
    return m_labelingAlgorithmIndex >= 0 &&
        m_labelingAlgorithmIndex < static_cast<int>(m_labelingAlgorithms.size()) &&
        m_labelingAlgorithms[static_cast<size_t>(m_labelingAlgorithmIndex)]->id() != QStringLiteral("none");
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

void MainWindow::createActions()
{
    auto* fileMenu = menuBar()->addMenu(QStringLiteral("File"));
    auto* openAction = fileMenu->addAction(QStringLiteral("Open Skeleton..."));
    connect(openAction, &QAction::triggered, this, &MainWindow::openSkeleton);

    m_defaultSkeletonMenu = fileMenu->addMenu(QStringLiteral("Default Skeletons"));
    connect(m_defaultSkeletonMenu, &QMenu::aboutToShow, this, &MainWindow::refreshDefaultSkeletonMenu);
    refreshDefaultSkeletonMenu();

    auto* viewMenu = menuBar()->addMenu(QStringLiteral("View"));
    auto* planarAction = viewMenu->addAction(QStringLiteral("Planar Skeleton"));
    connect(planarAction, &QAction::triggered, this, &MainWindow::showPlanarSkeleton);
    auto* legendAction = viewMenu->addAction(QStringLiteral("Color Legend"));
    connect(legendAction, &QAction::triggered, this, &MainWindow::showColorLegend);
    auto* analysisSettingsAction = viewMenu->addAction(QStringLiteral("Analysis Settings"));
    connect(analysisSettingsAction, &QAction::triggered, this, &MainWindow::showAnalysisSettings);

    auto* labelingMenu = menuBar()->addMenu(QStringLiteral("Labeling"));
    m_labelingActionGroup = new QActionGroup(this);
    m_labelingActionGroup->setExclusive(true);
    for (int i = 0; i < static_cast<int>(m_labelingAlgorithms.size()); ++i) {
        auto* action = labelingMenu->addAction(m_labelingAlgorithms[static_cast<size_t>(i)]->name());
        action->setCheckable(true);
        action->setData(i);
        if (i == m_labelingAlgorithmIndex) {
            action->setChecked(true);
        }
        m_labelingActionGroup->addAction(action);
    }
    connect(m_labelingActionGroup, &QActionGroup::triggered, this, [this](QAction* action) {
        applyLabelingAlgorithm(action->data().toInt());
    });

    auto* toolbar = addToolBar(QStringLiteral("Main"));
    toolbar->setMovable(false);

    toolbar->addAction(openAction);
    toolbar->addAction(planarAction);
    toolbar->addAction(legendAction);
    toolbar->addAction(analysisSettingsAction);

    m_highlightLeavesAction = toolbar->addAction(QStringLiteral("Highlight Leaves"));
    m_highlightLeavesAction->setCheckable(true);
    connect(m_highlightLeavesAction, &QAction::toggled, this, &MainWindow::setHighlightLeaves);

    m_highlightChainsAction = toolbar->addAction(QStringLiteral("Highlight Chains"));
    m_highlightChainsAction->setCheckable(true);
    m_highlightChainsAction->setChecked(m_highlightChains);
    connect(m_highlightChainsAction, &QAction::toggled, this, &MainWindow::setHighlightChains);

    m_showAxesAction = toolbar->addAction(QStringLiteral("Show Axes"));
    m_showAxesAction->setCheckable(true);
    m_showAxesAction->setChecked(true);
    connect(m_showAxesAction, &QAction::toggled, this, &MainWindow::setShowAxes);

    m_setCenterAction = toolbar->addAction(QStringLiteral("Set Center Joint"));
    m_setCenterAction->setEnabled(false);
    connect(m_setCenterAction, &QAction::triggered, this, &MainWindow::setSelectedJointAsCenter);

    m_resetCenterAction = toolbar->addAction(QStringLiteral("Reset Center"));
    m_resetCenterAction->setEnabled(false);
    connect(m_resetCenterAction, &QAction::triggered, this, &MainWindow::resetCenterJoint);

    m_deleteJointAction = toolbar->addAction(QStringLiteral("Delete Joint"));
    m_deleteJointAction->setShortcut(QKeySequence::Delete);
    m_deleteJointAction->setEnabled(false);
    connect(m_deleteJointAction, &QAction::triggered, this, &MainWindow::deleteSelectedJoint);

    m_playAnimationAction = toolbar->addAction(QStringLiteral("Play Animation"));
    m_playAnimationAction->setEnabled(false);
    connect(m_playAnimationAction, &QAction::triggered, this, &MainWindow::playAnimation);

    m_stopAnimationAction = toolbar->addAction(QStringLiteral("Stop Animation"));
    m_stopAnimationAction->setEnabled(false);
    connect(m_stopAnimationAction, &QAction::triggered, this, &MainWindow::stopAnimation);

    auto* resetAction = toolbar->addAction(QStringLiteral("Reset View"));
    connect(resetAction, &QAction::triggered, this, &MainWindow::resetView);
}

void MainWindow::createDock()
{
    auto* dock = new QDockWidget(QStringLiteral("Joints"), this);
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    m_jointView = new QTableView(dock);
    m_jointView->setModel(m_jointModel);
    m_jointView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_jointView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_jointView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_jointView->horizontalHeader()->setStretchLastSection(true);
    m_jointView->verticalHeader()->hide();

    connect(m_jointView->selectionModel(),
            &QItemSelectionModel::currentRowChanged,
            this,
            &MainWindow::updateSelectedJoint);

    dock->setWidget(m_jointView);
    addDockWidget(Qt::LeftDockWidgetArea, dock);

    auto* chainsDock = new QDockWidget(QStringLiteral("Chains"), this);
    chainsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);

    m_chainView = new QTableWidget(chainsDock);
    m_chainView->setColumnCount(38);
    m_chainView->setHorizontalHeaderLabels({
        QStringLiteral("ID"),
        QStringLiteral("Joints"),
        QStringLiteral("Bones"),
        QStringLiteral("Length"),
        QStringLiteral("Terminal"),
        QStringLiteral("Side"),
        QStringLiteral("Pair"),
        QStringLiteral("Pair Conf"),
        QStringLiteral("Centerline"),
        QStringLiteral("Center Score"),
        QStringLiteral("Static Role"),
        QStringLiteral("Static Conf"),
        QStringLiteral("Static 2nd"),
        QStringLiteral("Static 2 Conf"),
        QStringLiteral("Static Probs"),
        QStringLiteral("End Amp"),
        QStringLiteral("End Path"),
        QStringLiteral("Mean Vel"),
        QStringLiteral("Angular"),
        QStringLiteral("Contact"),
        QStringLiteral("Contact Dur"),
        QStringLiteral("Contact Segs"),
        QStringLiteral("Contact Phase"),
        QStringLiteral("Motion Role"),
        QStringLiteral("Motion Conf"),
        QStringLiteral("Motion 2nd"),
        QStringLiteral("Motion 2 Conf"),
        QStringLiteral("Motion Probs"),
        QStringLiteral("Final Role"),
        QStringLiteral("Final Conf"),
        QStringLiteral("Final 2nd"),
        QStringLiteral("Final 2 Conf"),
        QStringLiteral("Final Gap"),
        QStringLiteral("Conflict"),
        QStringLiteral("Final Probs"),
        QStringLiteral("Subtree"),
        QStringLiteral("Root Dist"),
        QStringLiteral("Direction"),
    });
    m_chainView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_chainView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_chainView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_chainView->horizontalHeader()->setStretchLastSection(true);
    m_chainView->verticalHeader()->hide();
    connect(m_chainView, &QTableWidget::cellClicked, this, &MainWindow::updateSelectedChain);

    chainsDock->setWidget(m_chainView);
    addDockWidget(Qt::BottomDockWidgetArea, chainsDock);

    auto* diagnosticsDock = new QDockWidget(QStringLiteral("Diagnostics"), this);
    diagnosticsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);

    m_diagnosticsView = new QTextEdit(diagnosticsDock);
    m_diagnosticsView->setReadOnly(true);
    m_diagnosticsView->setLineWrapMode(QTextEdit::NoWrap);
    m_diagnosticsView->setPlainText(QStringLiteral("No skeleton loaded."));

    diagnosticsDock->setWidget(m_diagnosticsView);
    addDockWidget(Qt::RightDockWidgetArea, diagnosticsDock);
}
