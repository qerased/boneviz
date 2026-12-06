#include "MainWindow.h"

#include <QAction>
#include <QActionGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QTableView>
#include <QTableWidget>
#include <QTextEdit>
#include <QToolBar>
#include <QUndoStack>
#include <QVBoxLayout>

void MainWindow::applyUiStyle()
{
    setStyleSheet(QStringLiteral(
        "QMainWindow { background: #f3f5f8; }"
        "QToolBar { background: #ffffff; border: 0; padding: 8px; spacing: 6px; }"
        "QToolButton { padding: 7px 10px; border-radius: 5px; }"
        "QToolButton:hover { background: #e4ecf7; }"
        "QToolButton:checked { background: #d7e5fa; }"
        "QDockWidget::title { background: #e8edf4; padding: 8px; }"
        "QTableView { background: #ffffff; alternate-background-color: #f5f7fb; border: 0; }"
        "QHeaderView::section { background: #e8edf4; border: 0; padding: 7px; }"
        "QLineEdit, QComboBox { padding: 6px; }"
        "QPushButton { padding: 6px 10px; }"
        "QLabel#summary { color: #23344b; font-size: 15px; font-weight: 600; padding: 8px; }"));
}

void MainWindow::createActions()
{
    auto* fileMenu = menuBar()->addMenu(tr("Файл"));
    auto* openAction = fileMenu->addAction(tr("1  Загрузить скелет…"));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, &MainWindow::openSkeleton);
    auto* openProjectAction = fileMenu->addAction(tr("Открыть разметку JSON…"));
    openProjectAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O));
    connect(openProjectAction, &QAction::triggered, this, &MainWindow::openProject);
    m_defaultSkeletonMenu = fileMenu->addMenu(tr("Примеры скелетов"));
    connect(m_defaultSkeletonMenu, &QMenu::aboutToShow, this, &MainWindow::refreshDefaultSkeletonMenu);
    refreshDefaultSkeletonMenu();
    fileMenu->addSeparator();
    m_saveAction = fileMenu->addAction(tr("4  Сохранить разметку"));
    m_saveAction->setObjectName(QStringLiteral("saveProjectAction"));
    m_saveAction->setShortcut(QKeySequence::Save);
    connect(m_saveAction, &QAction::triggered, this, [this] { saveProject(); });
    m_saveAsAction = fileMenu->addAction(tr("Сохранить разметку как…"));
    m_saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(m_saveAsAction, &QAction::triggered, this, [this] { saveProject(true); });

    auto* editMenu = menuBar()->addMenu(tr("Правка"));
    auto* undo = m_undoStack->createUndoAction(this, tr("Отменить"));
    undo->setShortcut(QKeySequence::Undo);
    auto* redo = m_undoStack->createRedoAction(this, tr("Повторить"));
    redo->setShortcut(QKeySequence::Redo);
    editMenu->addAction(undo);
    editMenu->addAction(redo);

    auto* labelingMenu = menuBar()->addMenu(tr("Авторазметка"));
    m_autoLabelAction = labelingMenu->addAction(tr("2  Пересчитать метки"));
    m_autoLabelAction->setObjectName(QStringLiteral("autoLabelAction"));
    m_autoLabelAction->setToolTip(tr("Повторить авторазметку. Ручные правки сохранятся."));
    connect(m_autoLabelAction, &QAction::triggered, this, &MainWindow::recalculateAnalysis);
    labelingMenu->addSeparator();
    m_labelingActionGroup = new QActionGroup(this);
    m_labelingActionGroup->setExclusive(true);
    for (int i = 0; i < static_cast<int>(m_labelingAlgorithms.size()); ++i) {
        auto* action = labelingMenu->addAction(m_labelingAlgorithms[i]->name() + tr(" — предварительный"));
        action->setCheckable(true);
        action->setData(i);
        action->setChecked(i == m_labelingAlgorithmIndex);
        m_labelingActionGroup->addAction(action);
    }
    connect(m_labelingActionGroup, &QActionGroup::triggered, this, [this](QAction* action) {
        applyLabelingAlgorithm(action->data().toInt());
    });

    auto* viewMenu = menuBar()->addMenu(tr("Вид"));
    auto* planarAction = viewMenu->addAction(tr("2D-схема / выбор сустава"));
    connect(planarAction, &QAction::triggered, this, &MainWindow::showPlanarSkeleton);
    auto* legendAction = viewMenu->addAction(tr("Легенда категорий"));
    connect(legendAction, &QAction::triggered, this, &MainWindow::showColorLegend);
    auto* resetAction = viewMenu->addAction(tr("Сбросить камеру"));
    connect(resetAction, &QAction::triggered, this, &MainWindow::resetView);
    auto* advanced = menuBar()->addMenu(tr("Дополнительно"));
    advanced->setObjectName(QStringLiteral("advancedMenu"));
    auto* settings = advanced->addAction(tr("Параметры анализа…"));
    connect(settings, &QAction::triggered, this, &MainWindow::showAnalysisSettings);
    m_highlightLeavesAction = advanced->addAction(tr("Подсветить листья"));
    m_highlightLeavesAction->setCheckable(true);
    connect(m_highlightLeavesAction, &QAction::toggled, this, &MainWindow::setHighlightLeaves);
    m_highlightChainsAction = advanced->addAction(tr("Цвета цепей вместо категорий"));
    m_highlightChainsAction->setCheckable(true);
    m_highlightChainsAction->setChecked(false);
    connect(m_highlightChainsAction, &QAction::toggled, this, &MainWindow::setHighlightChains);
    m_showAxesAction = advanced->addAction(tr("Оси координат"));
    m_showAxesAction->setCheckable(true);
    m_showAxesAction->setChecked(true);
    connect(m_showAxesAction, &QAction::toggled, this, &MainWindow::setShowAxes);
    m_setCenterAction = advanced->addAction(tr("Центрировать на выбранном суставе"));
    m_setCenterAction->setEnabled(false);
    connect(m_setCenterAction, &QAction::triggered, this, &MainWindow::setSelectedJointAsCenter);
    m_resetCenterAction = advanced->addAction(tr("Сбросить центр просмотра"));
    m_resetCenterAction->setEnabled(false);
    connect(m_resetCenterAction, &QAction::triggered, this, &MainWindow::resetCenterJoint);

    auto* toolbar = addToolBar(tr("Разметка"));
    toolbar->setMovable(false);
    toolbar->addAction(openAction);
    toolbar->addAction(m_autoLabelAction);
    toolbar->addAction(m_saveAction);
    toolbar->addSeparator();
    toolbar->addAction(undo);
    toolbar->addAction(redo);
    toolbar->addSeparator();
    toolbar->addAction(legendAction);
    m_playAnimationAction = toolbar->addAction(tr("▶ Первый клип"));
    m_playAnimationAction->setEnabled(false);
    connect(m_playAnimationAction, &QAction::triggered, this, &MainWindow::playAnimation);
    m_stopAnimationAction = toolbar->addAction(tr("■ Стоп"));
    m_stopAnimationAction->setEnabled(false);
    connect(m_stopAnimationAction, &QAction::triggered, this, &MainWindow::stopAnimation);
}

void MainWindow::createDock()
{
    auto* dock = new QDockWidget(tr("3  Проверить и исправить"), this);
    dock->setObjectName(QStringLiteral("labelEditorDock"));
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    auto* panel = new QWidget(dock);
    auto* panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(10, 10, 10, 10);
    m_jointSearch = new QLineEdit(panel);
    m_jointSearch->setObjectName(QStringLiteral("jointSearch"));
    m_jointSearch->setPlaceholderText(tr("Найти сустав по имени…"));
    panelLayout->addWidget(m_jointSearch);
    m_unknownOnly = new QCheckBox(tr("Только Unknown"), panel);
    panelLayout->addWidget(m_unknownOnly);
    connect(m_jointSearch, &QLineEdit::textChanged, this, [this] { filterJoints(); });
    connect(m_unknownOnly, &QCheckBox::toggled, this, [this] { filterJoints(); });
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    m_jointView = new QTableView(dock);
    m_jointView->setObjectName(QStringLiteral("jointTable"));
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

    m_jointView->setAlternatingRowColors(true);
    m_jointView->setShowGrid(false);
    m_jointView->setColumnHidden(1, true);
    m_jointView->setColumnHidden(2, true);
    m_jointView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_jointView->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    panelLayout->addWidget(m_jointView, 1);
    m_jointDetails = new QLabel(tr("Выберите сустав в списке или на 2D-схеме."), panel);
    m_jointDetails->setWordWrap(true);
    m_jointDetails->setTextFormat(Qt::PlainText);
    panelLayout->addWidget(m_jointDetails);
    auto* preliminary = new QLabel(tr("Категории legacy • предварительная разметка"), panel);
    preliminary->setWordWrap(true);
    panelLayout->addWidget(preliminary);
    m_categoryCombo = new QComboBox(panel);
    m_categoryCombo->setObjectName(QStringLiteral("categoryEditor"));
    for (int i = 0; i <= static_cast<int>(BoneCategory::Tail); ++i)
        m_categoryCombo->addItem(boneCategoryName(static_cast<BoneCategory>(i)), i);
    m_categoryCombo->setEnabled(false);
    panelLayout->addWidget(m_categoryCombo);
    connect(m_categoryCombo, &QComboBox::activated, this, [this](int) { editLabel(false); });
    m_resetLabelButton = new QPushButton(tr("Вернуть автоматическую метку"), panel);
    m_resetLabelButton->setEnabled(false);
    connect(m_resetLabelButton, &QPushButton::clicked, this, [this] { editLabel(true); });
    panelLayout->addWidget(m_resetLabelButton);
    dock->setMinimumWidth(310);
    dock->setWidget(panel);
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
    chainsDock->setObjectName(QStringLiteral("chainsDock"));
    chainsDock->hide();
    findChild<QMenu*>(QStringLiteral("advancedMenu"))->addAction(chainsDock->toggleViewAction());

    auto* diagnosticsDock = new QDockWidget(QStringLiteral("Diagnostics"), this);
    diagnosticsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);

    m_diagnosticsView = new QTextEdit(diagnosticsDock);
    m_diagnosticsView->setReadOnly(true);
    m_diagnosticsView->setLineWrapMode(QTextEdit::NoWrap);
    m_diagnosticsView->setPlainText(QStringLiteral("No skeleton loaded."));

    diagnosticsDock->setWidget(m_diagnosticsView);
    addDockWidget(Qt::RightDockWidgetArea, diagnosticsDock);
    diagnosticsDock->setObjectName(QStringLiteral("diagnosticsDock"));
    diagnosticsDock->hide();
    findChild<QMenu*>(QStringLiteral("advancedMenu"))->addAction(diagnosticsDock->toggleViewAction());
}
