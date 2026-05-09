#pragma once

#include "SkeletonImporter.h"
#include "PlanarSkeletonWidget.h"
#include "SkeletonTreeModel.h"
#include "SkeletonViewport.h"

#include <QMainWindow>

#include <memory>

class QAction;
class QMenu;
class QTableView;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void openSkeleton();
    void setHighlightLeaves(bool enabled);
    void setShowAxes(bool enabled);
    void setSelectedJointAsCenter();
    void resetCenterJoint();
    void resetView();
    void deleteSelectedJoint();
    void showPlanarSkeleton();
    void updateSelectedJoint(const QModelIndex& current);

private:
    void createActions();
    void createDock();
    bool loadSkeletonFromFile(const QString& path);
    QString defaultSkeletonsDir() const;
    void refreshDefaultSkeletonMenu();
    void selectJointById(int jointId);

    PlanarSkeletonWidget* m_planarWidget = nullptr;
    SkeletonViewport* m_viewport = nullptr;
    QTableView* m_jointView = nullptr;
    SkeletonTreeModel* m_jointModel = nullptr;
    QMenu* m_defaultSkeletonMenu = nullptr;
    QAction* m_highlightLeavesAction = nullptr;
    QAction* m_showAxesAction = nullptr;
    QAction* m_setCenterAction = nullptr;
    QAction* m_resetCenterAction = nullptr;
    QAction* m_deleteJointAction = nullptr;
    int m_selectedJointId = -1;
    int m_centerJointId = -1;
    std::shared_ptr<Skeleton> m_skeleton;
};
