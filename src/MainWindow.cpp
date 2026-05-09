#include "MainWindow.h"

#include <QAction>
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
#include <QToolBar>

#include <algorithm>
#include <vector>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    m_viewport = new SkeletonViewport(this);
    setCentralWidget(m_viewport);

    m_planarWidget = new PlanarSkeletonWidget(this);
    m_planarWidget->setWindowFlag(Qt::Window, true);
    connect(m_planarWidget, &PlanarSkeletonWidget::jointSelected, this, &MainWindow::selectJointById);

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

    loadSkeletonFromFile(path);
}

void MainWindow::setHighlightLeaves(bool enabled)
{
    m_viewport->setHighlightLeaves(enabled);
    m_planarWidget->setHighlightLeaves(enabled);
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

    m_skeleton = std::make_shared<Skeleton>(std::move(*skeleton));
    m_jointModel->setSkeleton(m_skeleton);
    m_viewport->setSkeleton(m_skeleton);
    m_planarWidget->setSkeleton(m_skeleton);
    m_viewport->clearCenterJoint();
    selectJointById(-1);
    m_centerJointId = -1;
    m_resetCenterAction->setEnabled(false);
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

void MainWindow::updateSelectedJoint(const QModelIndex& current)
{
    selectJointById(m_jointModel->jointIdAtRow(current.row()));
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

    auto* toolbar = addToolBar(QStringLiteral("Main"));
    toolbar->setMovable(false);

    toolbar->addAction(openAction);
    toolbar->addAction(planarAction);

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
