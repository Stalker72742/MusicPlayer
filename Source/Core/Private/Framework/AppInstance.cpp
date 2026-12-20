//
// Created by Stalker7274 on 17.04.2025.
//

#include "AppInstance.h"

#include <QAction>
#include <QApplication>
#include <QDebug>
#include <QIcon>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickWindow>

#include <QAppUpdater/AppControlServer.h>

#include <utility>

#include "AppConfigs.h"
#include "AppModule.h"
#include "Discord/DiscordSubsystem.h"
#include "Downloads/DownloadSubsystem.h"
#include "IconImageProvider.h"
#include "Library/LibrarySubsystem.h"
#include "Online/BrowserBridge.h"
#include "Queue/QueueSubsystem.h"
#include "Sync/SyncSubsystem.h"
#include "SyncViewModel.h"
#include "SystemMediaControls.h"
#include "YtDlp/DenoSubsystem.h"
#include "YtDlp/YtDlpSubsystem.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace
{
    const QString ShowWindowArgument = QStringLiteral("--show-window");
}

AppInstance* AppInstance::instance = nullptr;

AppInstance::AppInstance()
{
    Q_ASSERT_X(!instance, "AppInstance", "only one instance is allowed");
    instance = this;
}

AppInstance::~AppInstance()
{
    modules.clear();

    delete mediaControls;
    mediaControls = nullptr;

    delete engine;
    engine = nullptr;

    instance = nullptr;
}

AppInstance* AppInstance::getInstance()
{
    return instance;
}

bool AppInstance::init()
{
    QIcon appIcon(QStringLiteral(":/icons/ApplicationIcon/tray_16.png"));
    for (int size : {20, 24, 32, 40, 48})
        appIcon.addFile(QStringLiteral(":/icons/ApplicationIcon/taskbar_%1.png").arg(size), QSize(size, size));
    appIcon.addFile(QStringLiteral(":/icons/ApplicationIcon/icon_512.png"), QSize(512, 512));
    QApplication::setWindowIcon(appIcon);

    QApplication::setQuitOnLastWindowClosed(false);

    AppConfigs::RegisterAppConfigs();
    AppModule::RegisterConfigs();

    LibrarySubsystem::Get().Initialize();
    DownloadSubsystem::Get().Initialize();
    QueueSubsystem::Get().Initialize();

    controlServer = new QAppUpdater::AppControlServer(this);
    connect(controlServer, &QAppUpdater::AppControlServer::quitRequested, qApp, &QCoreApplication::quit,
        Qt::QueuedConnection);

    modules = AppModule::CreateRunning();

    if (!createMainWindow())
        return false;

    createMediaControls();
    startModules();

    DiscordSubsystem::Get().Start();

    YtDlpSubsystem::Get().StartAutoUpdate();
    DenoSubsystem::Get().EnsureInstalled();

    BrowserBridge::Get().Start();
    SyncViewModel::Get();
    SyncSubsystem::Get().Start();
    return true;
}

QQuickWindow* AppInstance::getMainWindow() const
{
    if (!engine || engine->rootObjects().isEmpty())
        return nullptr;

    return qobject_cast<QQuickWindow*>(engine->rootObjects().first());
}

void AppInstance::showMainWindow()
{
    if (QQuickWindow* window = getMainWindow())
    {
        window->setWindowStates(window->windowStates() & ~Qt::WindowMinimized);
        window->show();
        window->raise();
        window->requestActivate();
    }
}

void AppInstance::hideMainWindow()
{
    if (QQuickWindow* window = getMainWindow())
        window->hide();
}

void AppInstance::toggleMainWindow()
{
    if (isMainWindowShown())
        hideMainWindow();
    else
        showMainWindow();
}

void AppInstance::restart()
{
    bRestartRequested = true;
    QCoreApplication::quit();
}

void AppInstance::relaunch()
{
    QStringList arguments = QCoreApplication::arguments().mid(1);
    if (!arguments.contains(ShowWindowArgument))
        arguments.append(ShowWindowArgument);

    if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), arguments))
        qCritical() << "[AppInstance] Failed to start the app again";
}

bool AppInstance::mayStartHidden()
{
    return !QCoreApplication::arguments().contains(ShowWindowArgument);
}

void AppInstance::addMenuCommand(const QString& text, std::function<void()> onTriggered)
{
    auto* command = new QAction(text, this);
    connect(command, &QAction::triggered, this, [onTriggered = std::move(onTriggered)] { onTriggered(); });
    menuCommands.append(command);
    emit menuCommandAdded(command);
}

void AppInstance::notify(const QString& title, const QString& text, const std::function<void()>& onClick)
{
    emit notificationRequested(title, text, onClick);
}

bool AppInstance::isMainWindowShown() const
{
    const QQuickWindow* window = getMainWindow();
    return window && window->isVisible() && !(window->windowStates() & Qt::WindowMinimized);
}

bool AppInstance::createMainWindow()
{
    engine = new QQmlApplicationEngine();
    engine->addImageProvider(QStringLiteral("icons"), new IconImageProvider());
    engine->loadFromModule("SoundLink", "WindowsMainWindow");

    if (!getMainWindow())
    {
        qCritical() << "[AppInstance] Failed to load the main window";
        return false;
    }

    allowTaskbarMinimize();
    connect(getMainWindow(), &QWindow::visibleChanged, this, &AppInstance::allowTaskbarMinimize);
    return true;
}

void AppInstance::allowTaskbarMinimize()
{
#ifdef Q_OS_WIN
    QQuickWindow* window = getMainWindow();
    if (!window)
        return;

    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (!(style & WS_MINIMIZEBOX))
        SetWindowLongPtrW(hwnd, GWL_STYLE, style | WS_MINIMIZEBOX);
#endif
}

void AppInstance::createMediaControls()
{
    mediaControls = new SystemMediaControls(getMainWindow());
}

void AppInstance::startModules()
{
    for (const std::unique_ptr<AppModule>& module : modules)
        module->Start(*this);

    QStringList states;
    for (const AppModule::Info& info : AppModule::GetInfos())
    {
        const QString state = !AppModule::IsRunning(info.id) ? QStringLiteral(" (off)")
            : info.error.isEmpty()                           ? QString()
                                                             : QStringLiteral(" (failed)");
        states.append(info.id + state);
    }
    if (!states.isEmpty())
        qInfo() << "[AppInstance] Modules:" << states.join(QStringLiteral(", "));
}
