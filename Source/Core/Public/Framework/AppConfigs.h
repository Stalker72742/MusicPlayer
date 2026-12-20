//
// Created by Stalker7274 on 24.09.2026.
//

#pragma once

#include <QString>

#include "SoundLinkApi.h"

/// @brief Config ids and setting keys of the application, for use with QTomlUtils.
namespace AppConfigs
{
    /// @brief Id of the Settings config.
    ///
    /// User values live in `Saved/Settings.toml` (`Saved/Settings-<profile>.toml` under a profile, see GetProfile());
    /// defaults come from `Config/DefaultSettings.toml` and RegisterAppConfigs().
    inline const QString Settings = QStringLiteral("Settings");

    /// @brief Keys of every application setting in the Settings config.
    ///
    /// Only values that differ from the defaults are written to `Saved/Settings.toml`.
    namespace SettingsKeys
    {
        /// @brief bool: show the playing track in Discord (DiscordSubsystem).
        inline const QString DiscordPresence = QStringLiteral("general.discordPresence");

        /// @brief QStringList: folders scanned by LibrarySubsystem.
        inline const QString MusicScanFolders = QStringLiteral("library.musicScanFolders");
        /// @brief QString: folder with pictures of artists, albums and genres (ArtworkSubsystem).
        inline const QString ArtworkFolder = QStringLiteral("library.artworkFolder");
        /// @brief bool: look missing pictures up on Deezer.
        inline const QString FetchArtwork = QStringLiteral("library.fetchArtwork");

        /// @brief QString: endpoint id (AudioDevices); empty for the system default (followed when it changes).
        inline const QString OutputDevice = QStringLiteral("audio.outputDevice");

        /// @brief double 0..1: player volume, restored on start.
        inline const QString PlayerVolume = QStringLiteral("player.volume");
        /// @brief bool: shuffle, restored on start.
        inline const QString PlayerShuffle = QStringLiteral("player.shuffle");
        /// @brief QString `"off"` / `"all"` / `"one"`: repeat mode, restored on start.
        inline const QString PlayerRepeat = QStringLiteral("player.repeat");
        /// @brief bool: bring every track to the same loudness (PlayerSubsystem).
        inline const QString NormalizeVolume = QStringLiteral("player.normalizeVolume");
        /// @brief QString, one of AppConfigs::NormalizeTarget: the loudness tracks are brought to.
        inline const QString NormalizeTarget = QStringLiteral("player.normalizeTarget");

        /// @brief QString: id of the search backend tried first (`"innertube"`, `"ytdlp"`).
        inline const QString OnlineSearchSource = QStringLiteral("online.searchSource");
        /// @brief QString: id of the stream backend tried first (`"browser"`, `"ytdlp"`).
        inline const QString OnlineStreamSource = QStringLiteral("online.streamSource");

        /// @brief QString, one of AppConfigs::BrowserCookies.
        inline const QString OnlineBrowserCookies = QStringLiteral("online.browserCookies");

        /// @brief QString: where downloaded online tracks go.
        ///
        /// Inside a music folder by default, so a rescan finds them as the same tracks.
        inline const QString DownloadFolder = QStringLiteral("downloads.folder");
        /// @brief bool: hourly and failure-triggered yt-dlp updates (a missing yt-dlp is installed anyway).
        inline const QString AutoUpdateYtDlp = QStringLiteral("downloads.autoUpdateYtDlp");
        /// @brief QString, one of AppConfigs::AudioQuality: used for streams and downloads.
        inline const QString AudioQuality = QStringLiteral("downloads.quality");
        /// @brief QString, one of AppConfigs::DownloadFormat: the container downloads prefer.
        inline const QString DownloadFormat = QStringLiteral("downloads.format");
        /// @brief bool: a stream played from start to end becomes the track's downloaded copy.
        inline const QString SaveWhileListening = QStringLiteral("downloads.saveWhileListening");

        /// @brief QStringList: ids of the sections collapsed on the settings screen.
        inline const QString CollapsedSettingsSections = QStringLiteral("ui.collapsedSettingsSections");

        /// @brief bool: the page of an artist looks for more of their music on YouTube Music.
        inline const QString ArtistOnlineLookup = QStringLiteral("ui.artistOnlineLookup");

        /// @brief bool: sync with paired devices (SyncSubsystem).
        inline const QString SyncEnabled = QStringLiteral("sync.enabled");
        /// @brief QString: the name other devices see; empty for the computer name.
        inline const QString SyncDeviceName = QStringLiteral("sync.deviceName");
        /// @brief int: TCP port sessions are accepted on; the next free one of the ten after it when taken.
        inline const QString SyncPort = QStringLiteral("sync.port");
        /// @brief bool: ask the router for a port mapping (UPnP), so devices outside the network can connect.
        inline const QString SyncUpnp = QStringLiteral("sync.upnp");
        /// @brief bool: a file a paired device replaced or deleted waits for confirmation as a conflict.
        inline const QString SyncConfirmRemote = QStringLiteral("sync.confirmRemote");
        /// @brief QStringList: addresses ("host:port") of paired devices entered by hand, tried besides discovery.
        inline const QString SyncManualAddresses = QStringLiteral("sync.manualAddresses");
    }

    /// @brief Values of SettingsKeys::DownloadFormat. Picked among what the site serves, nothing is converted.
    namespace DownloadFormat
    {
        inline const QString Auto = QStringLiteral("auto"); ///< Whatever SettingsKeys::AudioQuality picks.
        inline const QString M4a = QStringLiteral("m4a");   ///< AAC in m4a.
        inline const QString Opus = QStringLiteral("opus"); ///< Opus in webm.
    }

    /// @brief Values of SettingsKeys::NormalizeTarget.
    namespace NormalizeTarget
    {
        inline const QString Quiet = QStringLiteral("quiet");   ///< -19 LUFS: room for dynamics, louder tracks are not cut.
        inline const QString Normal = QStringLiteral("normal"); ///< -14 LUFS, as streaming services do.
        inline const QString Loud = QStringLiteral("loud");     ///< -11 LUFS: quiet tracks are lifted only as far as their peaks allow.
    }

    /// @brief Values of SettingsKeys::AudioQuality.
    namespace AudioQuality
    {
        inline const QString Best = QStringLiteral("best");     ///< The best stream, usually Opus ~160 kbps.
        inline const QString High = QStringLiteral("high");     ///< AAC ~128 kbps (m4a): plays and tags everywhere.
        inline const QString Medium = QStringLiteral("medium"); ///< ~70 kbps, less traffic.
    }

    /// @brief Values of SettingsKeys::OnlineBrowserCookies: whether the browser extension may hand
    /// YouTube cookies to yt-dlp.
    namespace BrowserCookies
    {
        /// @brief Only for a logged-in browser's token or after a sign-in wall.
        inline const QString WhenNeeded = QStringLiteral("whenNeeded");
        /// @brief Cookies never leave the browser.
        inline const QString Never = QStringLiteral("never");
    }

    /// @brief Directory of the executable.
    SOUNDLINK_API QString GetAppRoot();

    /// @brief The profile named by the SOUNDLINK_PROFILE environment variable (1 to 16 letters and digits); empty
    /// without one or when the value is not a valid name.
    ///
    /// A profile is a separate set of everything the app keeps, so a second instance can run from the same folder,
    /// e.g. to try sync between two devices on one PC: settings in `Saved/Settings-<profile>.toml` and, because
    /// main() names the application "SoundLink-<profile>", data and cache in `%LOCALAPPDATA%/SoundLink-<profile>`.
    /// Its music folder defaults to `<app>/Music-<profile>` rather than the system Music folder, so instances don't
    /// share files.
    SOUNDLINK_API QString GetProfile();

    /// @brief Reads a bool from the Settings config.
    /// @param key A key from SettingsKeys.
    /// @param fallback Returned when the key is missing or holds another type.
    SOUNDLINK_API bool GetBool(const QString& key, bool fallback = false);
    /// @brief Reads a whole number from the Settings config.
    /// @param key A key from SettingsKeys.
    /// @param fallback Returned when the key is missing or holds another type.
    SOUNDLINK_API int GetInt(const QString& key, int fallback = 0);
    /// @brief Reads a number from the Settings config.
    /// @param key A key from SettingsKeys.
    /// @param fallback Returned when the key is missing or holds another type.
    SOUNDLINK_API double GetDouble(const QString& key, double fallback = 0);
    /// @brief Reads a string from the Settings config.
    /// @param key A key from SettingsKeys.
    /// @param fallback Returned when the key is missing or holds another type.
    SOUNDLINK_API QString GetString(const QString& key, const QString& fallback = {});

    /// @brief Registers the application configs and the code defaults of every setting.
    ///
    /// Called once from AppInstance::init(), before any subsystem reads its settings.
    void RegisterAppConfigs();
}
