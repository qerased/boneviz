#include "MainWindow.h"
#include "LabelingProject.h"
#include "SkeletonImporter.h"
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QFile>
#include <QMessageBox>
#include <QAbstractButton>
#include <QSurfaceFormat>
#include <QTemporaryDir>
#include <QTableView>
#include <QTimer>
#include <QUndoStack>
#include <iostream>

static void require(bool value, const char* message)
{
    if (!value) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}

int main(int argc, char** argv)
{
    QSurfaceFormat format;
    format.setDepthBufferSize(24);
    format.setVersion(2, 1);
    format.setProfile(QSurfaceFormat::CompatibilityProfile);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication app(argc, argv);
    QTemporaryDir directory;
    require(directory.isValid(), "temporary directory");
    QString asset = argc > 1 ? QString::fromLocal8Bit(argv[1]) : directory.filePath("rig.gltf");
    if (argc <= 1) {
        QFile file(asset);
        require(file.open(QIODevice::WriteOnly), "write fixture");
        file.write(R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"name":"Root","children":[1]},{"name":"Tip","translation":[0,1,0]}]})");
    }
    SkeletonImporter importer;
    auto rig = importer.loadFromFile(asset);
    require(rig.has_value() && rig->joints.size() >= 2, "import UI fixture");
    LabelingProject project;
    QString error;
    project.assetPath = asset;
    project.assetSha256 = LabelingProject::hashAsset(asset, &error);
    project.jointPaths = LabelingProject::pathsForSkeleton(*rig);
    for (const auto& joint : rig->joints) project.parentIds.push_back(joint.parentId);
    project.automatic.categories.assign(rig->joints.size(), BoneCategory::Unknown);
    project.automatic.categories[0] = BoneCategory::Root;
    const QString saved = directory.filePath("labels.json");
    require(project.save(saved, &error), "create known snapshot");
    MainWindow window;
    require(window.openFile(saved), "open saved project");
    window.show();
    QTimer::singleShot(200, &app, [&] {
        auto* dock = window.findChild<QDockWidget*>("labelEditorDock");
        require(dock && dock->isVisible(), "label editor visible");
        require(!window.findChild<QDockWidget*>("chainsDock")->isVisible(), "advanced chains hidden");
        auto* model = window.findChild<SkeletonTreeModel*>();
        auto* table = dock->findChild<QTableView*>();
        auto* combo = dock->findChild<QComboBox*>();
        auto* undo = window.findChild<QUndoStack*>();
        require(model && table && combo && undo, "editor controls present");
        table->setCurrentIndex(model->index(1, 0));
        require(combo->isEnabled(), "selected joint editable");
        const auto original = model->data(model->index(1, 3)).toString();
        const int chosen = combo->findData(static_cast<int>(BoneCategory::Wing));
        combo->setCurrentIndex(chosen);
        require(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, chosen)), "activate edit");
        require(model->data(model->index(1, 3)).toString() == "Wing", "manual label published");
        require(window.isWindowModified() && undo->canUndo(), "edit is dirty and undoable");
        undo->undo();
        require(model->data(model->index(1, 3)).toString() == original, "undo restores automatic");
        undo->redo();
        require(model->data(model->index(1, 3)).toString() == "Wing", "redo restores edit");
        require(QMetaObject::invokeMethod(&window, "recalculateAnalysis"), "recalculate");
        require(model->data(model->index(1, 3)).toString() == "Wing", "recalculation preserves override");
        QAction* save = nullptr;
        for (auto* action : window.findChildren<QAction*>())
            if (action->shortcut() == QKeySequence(QKeySequence::Save)) { save = action; break; }
        require(save && save->isEnabled(), "save action enabled");
        save->trigger();
        require(!window.isWindowModified(), "saved project is clean");
        auto restored = LabelingProject::load(saved, &error);
        require(restored && restored->effectiveLabels().categories[1] == BoneCategory::Wing,
                "UI save persists manual label");
        require(window.openFile(saved), "reopen saved project without recomputation");
        require(model->data(model->index(1, 3)).toString() == "Wing", "reopened edit preserved");
        if (argc <= 1) {
            // While opening B, the dirty current A is saved over the same JSON.
            // Re-read AND re-import A; never adopt the previously imported B.
            const QString otherAsset = directory.filePath("other.gltf");
            QFile other(otherAsset);
            require(other.open(QIODevice::WriteOnly), "write second rig");
            other.write(R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"name":"OtherRoot","children":[1]},{"name":"OtherTip","translation":[0,3,0]}]})");
            other.close();
            auto otherRig = importer.loadFromFile(otherAsset);
            require(otherRig.has_value(), "import second rig");
            LabelingProject otherProject;
            otherProject.assetPath = otherAsset;
            otherProject.assetSha256 = LabelingProject::hashAsset(otherAsset, &error);
            otherProject.jointPaths = LabelingProject::pathsForSkeleton(*otherRig);
            for (const auto& joint : otherRig->joints) otherProject.parentIds.push_back(joint.parentId);
            otherProject.automatic.categories.assign(otherRig->joints.size(), BoneCategory::Unknown);
            require(otherProject.save(saved, &error), "replace on-disk project with B");
            window.setWindowModified(true);
            QTimer::singleShot(0, &window, [&] {
                auto* prompt = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                require(prompt && prompt->button(QMessageBox::Save), "save prompt shown");
                prompt->button(QMessageBox::Save)->click();
            });
            require(window.openFile(saved), "reopen project overwritten during save");
            require(model->data(model->index(1, 0)).toString() == "Tip", "reimport current A, not stale B");
        }
        if (argc > 2) {
            // Capture the real automatic result, not the artificial test snapshot.
            require(window.openFile(asset), "open asset for preview");
            app.processEvents();
            require(window.grab().save(QString::fromLocal8Bit(argv[2])), "save screenshot");
        }
        std::cout << "UI: open, edit, undo, redo, recalculate, save and reopen passed\n";
        window.setWindowModified(false); // The optional preview is disposable test state.
        app.quit();
    });
    return app.exec();
}
