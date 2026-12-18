//
// Created by Stalker7274 on 17.04.2025.
//

#pragma once

#include <QObject>
#include <QString>

#include <memory>
#include <vector>

class AppModule;
class QQmlApplicationEngine;
namespace QAppUpdater { class AppControlServer; }
class QQuickWindow;
class SystemMediaControls;
class TrayIcon;

/// @brief Owns the UI: the QML engine with the main window, the tray icon, the OS media controls and the modules
/// built into this app (see AppModule).
///
/// Subsystems are independent singletons and are not owned here. Create one instance on the stack
/// in main() after QApplication.
class AppInstance : public QObject
{
    Q_OBJECT

public:
    AppInstance();
    ~AppInstance() override;

    AppInstance(const AppInstance&) = delete;
    AppInstance& operator=(const AppInstance&) = delete;

    /// @brief The running instance; nullptr before construction and after destruction.
    static AppInstance* getInstance();

    /// @brief Registers configs, starts the subsystems and loads the main window.
    /// @return false if the main window failed to load.
    bool init();

    /// @brief The QML engine that holds the main window.
    QQmlApplicationEngine* getEngine() const { return engine; }

    /// @brief The updater's line to this app: quit requests and, during a windowless install, its progress.
    QAppUpdater::AppControlServer* getControlServer() const { return controlServer; }

    /// @brief The root window of the QML engine, or nullptr if it is not loaded.
    QQuickWindow* getMainWindow() const;

    /// @brief The tray icon; nullptr before init().
    TrayIcon* getTrayIcon() const { return trayIcon; }

    /// @brief Whether restart() asked for the quit in progress; main() then calls relaunch().
    bool isRestartRequested() const { return bRestartRequested; }

    /// @brief Starts the app again with the same arguments, with its window shown even if it starts minimized.
    ///
    /// For the very end of main(): the subsystems have saved everything and let go of their ports by then.
    static void relaunch();

public slots:
    /// @brief Shows, restores and activates the main window.
    void showMainWindow();
    /// @brief Hides the main window to the tray.
    void hideMainWindow();
    /// @brief Shows the main window if it is hidden, hides it otherwise.
    void toggleMainWindow();
    /// @brief Quits the app and starts it again, e.g. to apply turned on or off modules.
    void restart();

private:
    bool createMainWindow();
    void createTrayIcon();
    void createMediaControls();
    void startModules();
    bool IsMainWindowShown() const;
    /// A frameless window has no WS_MINIMIZEBOX, so Windows does not minimize it on a click on its
    /// taskbar button; the style is added back (it draws nothing without a caption).
    void allowTaskbarMinimize();

    QQmlApplicationEngine* engine = nullptr;
    TrayIcon* trayIcon = nullptr;
    SystemMediaControls* mediaControls = nullptr;
    QAppUpdater::AppControlServer* controlServer = nullptr;
    std::vector<std::unique_ptr<AppModule>> modules;
    bool bRestartRequested = false;

    static AppInstance* instance;
};
