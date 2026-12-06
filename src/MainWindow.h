#pragma once

#include "SkeletonImporter.h"
#include "LabelingProject.h"
#include "SkeletonAnalysis.h"
#include "AnalysisSettingsWidget.h"
#include "labeling/SkeletonLabeling.h"
#include "labeling/SkeletonLabelingAlgorithm.h"
#include "labeling/SkeletonLabelingRegistry.h"
#include "SkeletonLegendWidget.h"
#include "PlanarSkeletonWidget.h"
#include "SkeletonTreeModel.h"
#include "SkeletonViewport.h"

#include <QMainWindow>
#include <QElapsedTimer>

#include <memory>
#include <vector>

class QAction;
class QActionGroup;
class QMenu;
class QTableView;
class QTableWidget;
class QTextEdit;
class QTimer;
class QLabel;
class QComboBox;
class QPushButton;
class QLineEdit;
class QCheckBox;
class QUndoStack;
class QCloseEvent;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    bool openFile(const QString& path);

private slots:
    void openSkeleton();
    void setHighlightLeaves(bool enabled);
    void setHighlightChains(bool enabled);
    void setShowAxes(bool enabled);
    void setSelectedJointAsCenter();
    void resetCenterJoint();
    void resetView();
    void showPlanarSkeleton();
    void showColorLegend();
    void showAnalysisSettings();
    void recalculateAnalysis();
    void applyLabelingAlgorithm(int algorithmIndex);
    void playAnimation();
    void stopAnimation();
    void advanceAnimation();
    void updateSelectedJoint(const QModelIndex& current);
    void updateSelectedChain(int row, int column);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void openProject();
    bool loadProjectFromFile(const QString& path);
    bool saveProject(bool saveAs = false);
    bool maybeSave();
    void adoptSkeleton(std::shared_ptr<Skeleton> skeleton);
    void publishLabels();
    void refreshEditor();
    void editLabel(bool reset);
    void updateDocumentState();
    void filterJoints();
    void applyUiStyle();
    void createActions();
    void createDock();
    bool loadSkeletonFromFile(const QString& path);
    QString defaultSkeletonsDir() const;
    void refreshDefaultSkeletonMenu();
    void selectJointById(int jointId);
    void updateLabeling();
    bool isLabelingEnabled() const;
    void updateAnimationActions();
    void updateDiagnostics();
    void updateChains();

    SkeletonLegendWidget* m_legendWidget = nullptr;
    AnalysisSettingsWidget* m_analysisSettingsWidget = nullptr;
    PlanarSkeletonWidget* m_planarWidget = nullptr;
    SkeletonViewport* m_viewport = nullptr;
    QTimer* m_animationTimer = nullptr;
    QTableView* m_jointView = nullptr;
    QTableWidget* m_chainView = nullptr;
    QTextEdit* m_diagnosticsView = nullptr;
    SkeletonTreeModel* m_jointModel = nullptr;
    QMenu* m_defaultSkeletonMenu = nullptr;
    QActionGroup* m_labelingActionGroup = nullptr;
    QAction* m_highlightLeavesAction = nullptr;
    QAction* m_highlightChainsAction = nullptr;
    QAction* m_showAxesAction = nullptr;
    QAction* m_setCenterAction = nullptr;
    QAction* m_resetCenterAction = nullptr;
    QAction* m_playAnimationAction = nullptr;
    QAction* m_stopAnimationAction = nullptr;
    int m_selectedJointId = -1;
    int m_centerJointId = -1;
    int m_labelingAlgorithmIndex = 0;
    size_t m_animationIndex = 0;
    double m_animationTimeOffset = 0.0;
    QElapsedTimer m_animationClock;
    std::shared_ptr<Skeleton> m_skeleton;
    std::shared_ptr<SkeletonLabeling> m_labeling;
    std::vector<std::unique_ptr<SkeletonLabelingAlgorithm>> m_labelingAlgorithms;
    std::vector<SkeletonAnalysisChain> m_chains;
    std::vector<ChainMotionFeatures> m_chainMotionFeatures;
    int m_selectedChainId = -1;
    bool m_highlightChains = false;
    LabelingProject m_project;
    QString m_projectPath;
    bool m_analysisDirty = false;
    QUndoStack* m_undoStack = nullptr;
    QAction* m_saveAction = nullptr;
    QAction* m_saveAsAction = nullptr;
    QAction* m_autoLabelAction = nullptr;
    QLabel* m_summary = nullptr;
    QLabel* m_jointDetails = nullptr;
    QComboBox* m_categoryCombo = nullptr;
    QPushButton* m_resetLabelButton = nullptr;
    QLineEdit* m_jointSearch = nullptr;
    QCheckBox* m_unknownOnly = nullptr;
};
