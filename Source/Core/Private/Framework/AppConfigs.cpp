//
// Created by Stalker7274 on 24.09.2026.
//

#include "AppConfigs.h"

#include <QCoreApplication>
#include <QDebug>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>

#include <QTomlUtils/QTomlUtils.h>

QString AppConfigs::GetAppRoot()
{
    return QCoreApplication::applicationDirPath();
}

QString AppConfigs::GetProfile()
{
    static const QString profile = []
    {
        const QString value = qEnvironmentVariable("SOUNDLINK_PROFILE").trimmed();
        static const QRegularExpression validName(QStringLiteral("^[A-Za-z0-9]{1,16}$"));
        return validName.match(value).hasMatch() ? value : QString();
    }();
    return profile;
}

bool AppConfigs::GetBool(const QString& key, bool fallback)
{
    return QTomlUtils::FindPropertyValue<bool>(Settings, key).value_or(fallback);
}

double AppConfigs::GetDouble(const QString& key, double fallback)
{
    return QTomlUtils::FindPropertyValue<double>(Settings, key).value_or(fallback);
}

QString AppConfigs::GetString(const QString& key, const QString& fallback)
{
    return QTomlUtils::FindPropertyValue<QString>(Settings, key).value_or(fallback);
}

void AppConfigs::RegisterAppConfigs()
{
    const QString appRoot = GetAppRoot();
    const QString profile = GetProfile();
    const QString settingsFile = profile.isEmpty() ? QStringLiteral("/Saved/Settings.toml")
                                                   : QStringLiteral("/Saved/Settings-%1.toml").arg(profile);

    if (!QTomlUtils::RegisterConfig(Settings, appRoot + settingsFile, appRoot + "/Config/DefaultSettings.toml"))
    {
        qCritical() << "[AppConfigs] Failed to register config" << Settings;
        return;
    }

    QStringList musicFolders;

    const QString systemMusic = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    const QString profileMusic = appRoot + "/Music-" + profile;
    if (!profile.isEmpty())
    {
        musicFolders.append(profileMusic);
    }
    else
    {
        if (!systemMusic.isEmpty())
        {
            musicFolders.append(systemMusic);
        }
        musicFolders.append(appRoot + "/Music");
    }

    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::CloseToTray, true);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::StartMinimized, false);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::DiscordPresence, true);

    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::MusicScanFolders, musicFolders);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::ArtworkFolder,
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/artwork");
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::FetchArtwork, true);

    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::OutputDevice, QString());

    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::PlayerVolume, 0.8);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::PlayerShuffle, false);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::PlayerRepeat, QStringLiteral("off"));
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::NormalizeVolume, true);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::NormalizeTarget, NormalizeTarget::Normal);

    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::AutoUpdateYtDlp, true);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::AudioQuality, AudioQuality::High);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::DownloadFormat, DownloadFormat::Auto);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::SaveWhileListening, false);

    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::OnlineSearchSource, QStringLiteral("innertube"));
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::OnlineStreamSource, QStringLiteral("browser"));
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::OnlineBrowserCookies, BrowserCookies::WhenNeeded);

    const QString musicRoot = !profile.isEmpty() ? profileMusic : (systemMusic.isEmpty() ? appRoot + "/Music" : systemMusic);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::DownloadFolder, musicRoot + "/SoundLink");

    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::CollapsedSettingsSections, QStringList{QStringLiteral("online.advanced")});
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::ArtistOnlineLookup, true);

    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::SyncEnabled, false);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::SyncDeviceName, QString());
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::SyncPort, 47777);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::SyncUpnp, true);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::SyncConfirmRemote, false);
    QTomlUtils::SetDefaultValue(Settings, SettingsKeys::SyncManualAddresses, QStringList());
}
