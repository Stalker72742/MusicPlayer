//
// Created by Stalker7274 on 18.12.2026.
//

#include <QCoreApplication>
#include <QEvent>
#include <QQuickWindow>

#include "AppConfigs.h"
#include "AppInstance.h"
#include "AppModule.h"
#include "TrayIcon.h"

namespace
{
    const QString CloseToTray = QStringLiteral("closeToTray");
    const QString StartMinimized = QStringLiteral("startMinimized");

    bool GetSetting(const QString& name)
    {
        return AppConfigs::GetBool(AppModule::GetSettingKey(QStringLiteral("tray"), name));
    }

    class TrayModule final : public QObject, public AppModule
    {
    public:
        void Start(AppInstance& app) override
        {
            icon = std::make_unique<TrayIcon>();
            connect(icon.get(), &TrayIcon::toggleRequested, &app, &AppInstance::toggleMainWindow);
            connect(icon.get(), &TrayIcon::quitRequested, qApp, &QCoreApplication::quit);

            for (QAction* command : app.getMenuCommands())
                icon->AddAction(command);
            connect(&app, &AppInstance::menuCommandAdded, icon.get(), &TrayIcon::AddAction);
            connect(&app, &AppInstance::notificationRequested, icon.get(), &TrayIcon::ShowMessage);

            window = app.getMainWindow();
            const auto updateWindowItem = [this, &app] { icon->SetWindowShown(app.isMainWindowShown()); };
            connect(window, &QWindow::visibleChanged, icon.get(), updateWindowItem);
            connect(window, &QWindow::windowStateChanged, icon.get(), updateWindowItem);
            window->installEventFilter(this);
            updateWindowItem();

            icon->show();

            if (GetSetting(StartMinimized) && AppInstance::mayStartHidden())
                app.hideMainWindow();
        }

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override
        {
            if (watched != window || event->type() != QEvent::Close || !GetSetting(CloseToTray))
                return QObject::eventFilter(watched, event);

            window->hide();
            event->ignore();
            return true;
        }

    private:
        std::unique_ptr<TrayIcon> icon;
        QQuickWindow* window = nullptr;
    };
}

SOUNDLINK_REGISTER_MODULE(TrayModule,
    .id = "tray",
    .title = "Tray icon",
    .description = "Shows and hides the window, holds the app's menu and notifications",
    .icon = "tray",
    .settings = []
    {
        return QList<ModuleSetting>{
            {.name = CloseToTray,
                .title = QStringLiteral("Close to tray"),
                .description = QStringLiteral("Keep playing in the tray when the window is closed; otherwise closing quits"),
                .defaultValue = true,
                .formerKey = QStringLiteral("general.closeToTray")},
            {.name = StartMinimized,
                .title = QStringLiteral("Start minimized"),
                .description = QStringLiteral("Start in the tray without showing the window"),
                .defaultValue = false,
                .formerKey = QStringLiteral("general.startMinimized")},
        };
    })
