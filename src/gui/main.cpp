#include "gui/main_window.h"
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QIcon>
#include <QLibraryInfo>
#include <QLocale>
#include <QStyleFactory>
#include <QTranslator>

int main(int argc, char* argv[]) {
    QApplication application(argc, argv);
#ifdef _WIN32
    if (auto* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        application.setStyle(fusion);
    }
#endif
    QLocale::setDefault(QLocale(QLocale::Chinese, QLocale::China));
    QTranslator qtTranslator;
    const QLocale zhLocale(QLocale::Chinese, QLocale::China);
    const bool loadedFromQt = qtTranslator.load(
        zhLocale, QStringLiteral("qtbase"), QStringLiteral("_"),
        QLibraryInfo::path(QLibraryInfo::TranslationsPath));
    const bool loadedFromApp = loadedFromQt || qtTranslator.load(
        zhLocale, QStringLiteral("qtbase"), QStringLiteral("_"),
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("translations")));
    if (loadedFromApp) {
        application.installTranslator(&qtTranslator);
    }
    QApplication::setApplicationName("FPGA HDL Static Analyzer");
    QApplication::setApplicationVersion("2.2.0");
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/branding/app-icon.png")));
    fpga::gui::MainWindow window;
    window.show();
    if (application.arguments().size() > 1) window.openProjectPath(application.arguments().at(1));
    return application.exec();
}
