//
// Created by Stalker7274 on 18.12.2026.
//

#include <QCoreApplication>
#include <QEvent>
#include <QQuickWindow>

#include "AppInstance.h"
#include "AppModule.h"
#include "TrayIcon.h"
#include "TrayMeta.h"

class TrayModule final : public AppModule
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID SOUNDLINK_PLUGIN_IID)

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

        if (meta.startMinimized.Get() && AppInstance::mayStartHidden())
            app.hideMainWindow();
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched != window || event->type() != QEvent::Close || !meta.closeToTray.Get())
            return AppModule::eventFilter(watched, event);

        window->hide();
        event->ignore();
        return true;
    }

private:
    TrayMeta meta;
    std::unique_ptr<TrayIcon> icon;
    QQuickWindow* window = nullptr;
};

#include "TrayModule.moc"
