#include "MainWindow.h"

#include <QAction>
#include <QDockWidget>
#include <QFileDialog>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QMessageBox>
#include <QStatusBar>
#include <QTableView>
#include <QToolBar>

#include <algorithm>
#include <vector>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    m_viewport = new SkeletonViewport(this);
    setCentralWidget(m_viewport);

    m_jointModel = new SkeletonTreeModel(this);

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

    SkeletonImporter importer;
    auto skeleton = importer.loadFromFile(path);
    if (!skeleton) {
        QMessageBox::critical(this,
                              QStringLiteral("Could not open skeleton"),
                              importer.lastError());
        return;
    }

    m_skeleton = std::make_shared<Skeleton>(std::move(*skeleton));
    m_jointModel->setSkeleton(m_skeleton);
    m_viewport->setSkeleton(m_skeleton);
    m_viewport->setSelectedJoint(-1);
    m_viewport->clearCenterJoint();
    m_selectedJointId = -1;
    m_centerJointId = -1;
    m_setCenterAction->setEnabled(false);
    m_resetCenterAction->setEnabled(false);
    m_deleteJointAction->setEnabled(false);
    statusBar()->showMessage(QStringLiteral("Loaded %1 joints").arg(m_skeleton->joints.size()), 5000);
}

void MainWindow::setHighlightLeaves(bool enabled)
{
    m_viewport->setHighlightLeaves(enabled);
}

void MainWindow::setShowAxes(bool enabled)
{
    m_viewport->setShowAxes(enabled);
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
    m_jointView->clearSelection();
    m_selectedJointId = -1;
    m_viewport->setSelectedJoint(-1);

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

    m_setCenterAction->setEnabled(false);
    m_deleteJointAction->setEnabled(false);
    statusBar()->showMessage(QStringLiteral("Deleted %1 joint(s)").arg(deletedCount), 3000);
}

void MainWindow::updateSelectedJoint(const QModelIndex& current)
{
    m_selectedJointId = m_jointModel->jointIdAtRow(current.row());
    m_viewport->setSelectedJoint(m_selectedJointId);
    m_setCenterAction->setEnabled(m_selectedJointId >= 0);
    m_deleteJointAction->setEnabled(m_selectedJointId >= 0);
}

void MainWindow::createActions()
{
    auto* toolbar = addToolBar(QStringLiteral("Main"));
    toolbar->setMovable(false);

    auto* openAction = toolbar->addAction(QStringLiteral("Open Skeleton..."));
    connect(openAction, &QAction::triggered, this, &MainWindow::openSkeleton);

    m_highlightLeavesAction = toolbar->addAction(QStringLiteral("Highlight Leaves"));
    m_highlightLeavesAction->setCheckable(true);
    connect(m_highlightLeavesAction, &QAction::toggled, this, &MainWindow::setHighlightLeaves);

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
}
