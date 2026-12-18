//
// Created by Stalker7274 on 07.11.2026.
//

#include <QDebug>
#include <QDesktopServices>
#include <QKeySequence>
#include <QQuickWindow>
#include <QShortcut>
#include <QUrl>

#include "AppConfigs.h"
#include "AppInstance.h"
#include "AppModule.h"
#include "MemoryDump.h"

namespace
{
    constexpr double DefaultKeptReports = 50;

    class MemoryDumpModule final : public AppModule
    {
    public:
        void Start(AppInstance& app) override
        {
            app.addMenuCommand(QStringLiteral("Dump memory"), [&app] { Dump(app); });

            if (QQuickWindow* window = app.getMainWindow())
            {
                auto* shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+M")), window);
                QObject::connect(shortcut, &QShortcut::activated, window, [&app] { Dump(app); });
            }
        }

    private:
        static void Dump(AppInstance& app)
        {
            const QString key = AppModule::GetSettingKey(QStringLiteral("memoryDump"), QStringLiteral("keepReports"));
            const QString path = MemoryDump::Write({}, qRound(AppConfigs::GetDouble(key, DefaultKeptReports)));
            qInfo() << "[MemoryDump] Written:" << path;

            if (path.isEmpty())
                app.notify(QStringLiteral("Memory dump"),
                    QStringLiteral("Could not write to %1").arg(MemoryDump::GetDirectory()));
            else
                app.notify(QStringLiteral("Memory dump written"), path,
                    [path] { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); });
        }
    };
}

SOUNDLINK_REGISTER_MODULE(MemoryDumpModule,
    .id = "memoryDump",
    .title = "Memory dump",
    .description = "Writes a report of what the app holds in memory, for hunting leaks. Tray menu › Dump memory, or Ctrl+Shift+M",
    .settings = []
    {
        return QList<ModuleSetting>{
            {.name = QStringLiteral("keepReports"),
                .title = QStringLiteral("Reports to keep"),
                .description = QStringLiteral("Older ones are deleted when a new report is written"),
                .defaultValue = DefaultKeptReports,
                .minimum = 10,
                .maximum = 200,
                .step = 10},
        };
    })
