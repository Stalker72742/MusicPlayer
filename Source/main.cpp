#include <QApplication>

#include <QAppUpdater/InstallLayout.h>

#include "AppConfigs.h"
#include "AppInstance.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    const QString profile = AppConfigs::GetProfile();
    QApplication::setApplicationName(profile.isEmpty() ? QStringLiteral("SoundLink") : QStringLiteral("SoundLink-") + profile);
    QApplication::setApplicationVersion(QStringLiteral(SOUNDLINK_VERSION));

    QAppUpdater::InstallLayout::removeLeftovers(QAppUpdater::InstallLayout::rootDir());

    AppInstance appInstance;
    if (!appInstance.init())
        return -1;

    return QApplication::exec();
}
