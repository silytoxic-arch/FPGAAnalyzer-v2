#include "gui/main_window.h"
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QLibraryInfo>
#include <QLocale>
#include <QStyleFactory>
#include <QTranslator>
#include <exception>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>
#include <cstdlib>

namespace {

void writeWindowsCrashLog(const char* kind, unsigned long code, const void* address) {
    wchar_t baseDir[MAX_PATH]{};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", baseDir, MAX_PATH);
    std::wstring dir = (n > 0 && n < MAX_PATH) ? std::wstring(baseDir) : std::wstring(L".");
    dir += L"\\FPGAAnalyzer";
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring logPath = dir + L"\\crash.log";
    HANDLE h = CreateFileW(logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        char line[256]{};
        const int len = std::snprintf(line, sizeof(line),
            "[%04u-%02u-%02u %02u:%02u:%02u] %s code=0x%08lX addr=%p\r\n",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
            kind, code, address);
        if (len > 0) {
            DWORD written = 0;
            WriteFile(h, line, static_cast<DWORD>(len), &written, nullptr);
        }
        CloseHandle(h);
    }
}

LONG WINAPI windowsUnhandledExceptionFilter(EXCEPTION_POINTERS* info) {
    const unsigned long code = (info && info->ExceptionRecord) ? info->ExceptionRecord->ExceptionCode : 0;
    const void* addr = (info && info->ExceptionRecord) ? info->ExceptionRecord->ExceptionAddress : nullptr;
    writeWindowsCrashLog("SEH_EXCEPTION", code, addr);
    return EXCEPTION_EXECUTE_HANDLER;
}

void installWindowsCrashHandlers() {
    SetUnhandledExceptionFilter(&windowsUnhandledExceptionFilter);
    std::set_terminate([] {
        writeWindowsCrashLog("STD_TERMINATE", 0, nullptr);
        std::abort();
    });
}

} // namespace
#endif

int main(int argc, char* argv[]) {
#ifdef _WIN32
    installWindowsCrashHandlers();
#endif
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication application(argc, argv);
#ifdef _WIN32
    if (auto* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        application.setStyle(fusion);
    }
    QFont uiFont(QStringLiteral("Microsoft YaHei UI"));
    uiFont.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Microsoft YaHei")});
    uiFont.setPointSizeF(9.5);
    uiFont.setStyleStrategy(QFont::PreferAntialias);
    uiFont.setHintingPreference(QFont::PreferVerticalHinting);
    application.setFont(uiFont);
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
    QApplication::setApplicationVersion("2.3.0");
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/branding/app-icon.png")));
    fpga::gui::MainWindow window;
    window.show();
    if (application.arguments().size() > 1) window.openProjectPath(application.arguments().at(1));
    return application.exec();
}
