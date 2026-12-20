//
// Created by Stalker7274 on 07.11.2026.
//

#include <QDebug>
#include <QDesktopServices>
#include <QKeySequence>
#include <QQuickWindow>
#include <QShortcut>
#include <QUrl>

#include "AppInstance.h"
#include "AppModule.h"
#include "MemoryDump.h"
#include "MemoryDumpMeta.h"

class MemoryDumpModule final : public AppModule
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID SOUNDLINK_PLUGIN_IID)

public:
    void Start(AppInstance& app) override
    {
        app.addMenuCommand(QStringLiteral("Dump memory"), [this, &app] { Dump(app); });

        if (QQuickWindow* window = app.getMainWindow())
        {
            auto* shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+M")), window);
            connect(shortcut, &QShortcut::activated, this, [this, &app] { Dump(app); });
        }
    }

private:
    void Dump(AppInstance& app) const
    {
        const QString path = MemoryDump::Write({}, qRound(meta.keepReports.Get()));
        qInfo() << "[MemoryDump] Written:" << path;

        if (path.isEmpty())
            app.notify(QStringLiteral("Memory dump"),
                QStringLiteral("Could not write to %1").arg(MemoryDump::GetDirectory()));
        else
            app.notify(QStringLiteral("Memory dump written"), path,
                [path] { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); });
    }

    MemoryDumpMeta meta;
};

#include "MemoryDumpModule.moc"
