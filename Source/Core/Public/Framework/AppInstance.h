//
// Created by Stalker7274 on 17.04.2025.
//

#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>
#include <vector>

#include "SoundLinkApi.h"

class AppModule;
class QAction;
class QQmlApplicationEngine;
namespace QAppUpdater { class AppControlServer; }
class QQuickWindow;
class SystemMediaControls;

/// @brief Owns the UI: the QML engine with the main window, the OS media controls and the plugins (see
/// AppModule).
///
/// Subsystems are independent singletons and are not owned here. Create one instance on the stack
/// in main() after QApplication.
class SOUNDLINK_API AppInstance : public QObject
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

    /// @brief Whether the main window is on the screen, i.e. neither hidden nor minimized.
    bool isMainWindowShown() const;

    /// @brief Whether a module may hide the window at startup: not after relaunch(), which promises to show it.
    static bool mayStartHidden();

    /// @brief Offers a command for the app's menu. The app has no menu of its own: a module that has one shows them
    /// all, whichever of the two starts first.
    void addMenuCommand(const QString& text, std::function<void()> onTriggered);
    const QList<QAction*>& getMenuCommands() const { return menuCommands; }

    /// @brief Shows a short system notification if there is a module that can; otherwise nothing happens.
    /// @param onClick Called if the user clicks the notification.
    void notify(const QString& title, const QString& text, const std::function<void()>& onClick = {});

    /// @brief Whether restart() asked for the quit in progress; main() then calls relaunch().
    bool isRestartRequested() const { return bRestartRequested; }

    /// @brief Starts the app again with the same arguments, with its window shown even if it starts minimized.
    ///
    /// For the very end of main(): the subsystems have saved everything and let go of their ports by then.
    static void relaunch();

public slots:
    /// @brief Shows, restores and activates the main window.
    void showMainWindow();
    /// @brief Hides the main window; only for a module that can bring it back.
    void hideMainWindow();
    /// @brief Shows the main window if it is hidden, hides it otherwise.
    void toggleMainWindow();
    /// @brief Quits the app and starts it again, e.g. to apply turned on or off modules.
    void restart();

signals:
    /// @brief addMenuCommand() was called.
    void menuCommandAdded(QAction* command);
    /// @brief notify() was called.
    void notificationRequested(const QString& title, const QString& text, const std::function<void()>& onClick);

private:
    bool createMainWindow();
    void createMediaControls();
    void startModules();
    /// A frameless window has no WS_MINIMIZEBOX, so Windows does not minimize it on a click on its
    /// taskbar button; the style is added back (it draws nothing without a caption).
    void allowTaskbarMinimize();

    QQmlApplicationEngine* engine = nullptr;
    SystemMediaControls* mediaControls = nullptr;
    QAppUpdater::AppControlServer* controlServer = nullptr;
    std::vector<std::unique_ptr<AppModule>> modules;
    QList<QAction*> menuCommands;
    bool bRestartRequested = false;

    static AppInstance* instance;
};
