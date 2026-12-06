#include "MainWindow.h"

#include <QApplication>
#include <QSurfaceFormat>
#include <QCommandLineParser>

int main(int argc, char* argv[])
{
    QSurfaceFormat format;
    format.setDepthBufferSize(24);
    format.setVersion(2, 1);
    format.setProfile(QSurfaceFormat::CompatibilityProfile);
    QSurfaceFormat::setDefaultFormat(format);

    QApplication app(argc, argv);

    QCoreApplication::setApplicationName(QStringLiteral("BoneViz"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.2.0"));
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Skeleton labeling: load, review, edit and save JSON."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Skeleton asset or BoneViz project JSON."), QStringLiteral("[file]"));
    parser.process(app);
    if (parser.positionalArguments().size() > 1) parser.showHelp(1);

    MainWindow window;
    window.show();
    if (!parser.positionalArguments().isEmpty()) window.openFile(parser.positionalArguments().first());

    return app.exec();
}
