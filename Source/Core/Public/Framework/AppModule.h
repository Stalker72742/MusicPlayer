//
// Created by Stalker7274 on 07.11.2026.
//

#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include <memory>
#include <vector>

#include "ModuleMeta.h"
#include "SoundLinkApi.h"

class AppInstance;

/// @brief Q_PLUGIN_METADATA of a module's DLL. Holds the version of the app it is built for: modules use the app's
/// classes directly, so one built for another major or minor version is not loaded.
#define SOUNDLINK_PLUGIN_IID "SoundLink.Plugin/" SOUNDLINK_API_VERSION

/// @brief An optional part of the app in DLLs of its own; the UI calls it a plugin.
///
/// The app never names a module: it looks for them in the `Mods` folder next to the exe. Putting a folder there adds
/// the plugin, deleting it removes the plugin. A module is a folder named with letters and digits with two DLLs:
/// - `Mods/Lyrics/Lyrics.Meta.dll` says what the module is, see ModuleMeta. The app always loads it, so it needs
///   nothing but the app and Qt Core.
/// - `Mods/Lyrics/Lyrics.dll` is the module: a Qt plugin whose class derives from AppModule. It is loaded only if the
///   module is turned on, so whatever it depends on or breaks does not matter while it is off. Third-party DLLs it
///   links to can lie next to it.
/// @code
/// class LyricsModule final : public AppModule
/// {
///     Q_OBJECT
///     Q_PLUGIN_METADATA(IID SOUNDLINK_PLUGIN_IID)
///
/// public:
///     void Start(AppInstance& app) override;
///
/// private:
///     LyricsMeta meta;
/// };
/// @endcode
/// soundlink_add_plugin() in CMakeLists.txt builds both.
///
/// In a plugin everything of the app marked with SOUNDLINK_API is the app's own, e.g. PlayerSubsystem::Get() is the
/// player the user hears. AppInstance gives the rest: the main window, menu commands, notifications.
///
/// Turning a module on or off only writes the setting: it takes effect when the app starts next time, so a module
/// never has to take back what it plugged in.
class SOUNDLINK_API AppModule : public QObject
{
    Q_OBJECT

public:
    /// @brief A plugin found in the folder as the settings and the UI see it.
    ///
    /// If its description could not be loaded, the name of the folder stands for the id and the title.
    struct Info
    {
        QString id;
        QString title;
        QString description;
        QString icon;
        QList<ModuleSetting> settings;
        QString file;  ///< Path of the module's DLL, not of the description.
        QString error; ///< Why the plugin cannot run; empty if it can, or if it is off and was not tried.
    };

    AppModule();
    ~AppModule() override;

    /// @brief Plugs the module into the app. Called once, when the main window exists.
    virtual void Start(AppInstance& app) = 0;

    /// @brief Called after a setting of the module was changed or reset in Settings › Plugins.
    ///
    /// The new value is already in the config:
    /// @code
    /// void OnSettingChanged(const ModuleSetting& setting) override
    /// {
    ///     if (meta.fontSize.Is(setting))
    ///         view->SetFontSize(meta.fontSize.Get());
    /// }
    /// @endcode
    /// A slider calls it for every step it is dragged over. The switch of the module is not a setting, and the values
    /// the module starts with it reads itself.
    /// @param setting The setting as the description declares it.
    virtual void OnSettingChanged(const ModuleSetting& setting);

    /// @brief Every plugin in the folder, on or off, in the order of the titles. The folder is read once.
    static const QList<Info>& GetInfos();

    /// @brief Registers the defaults of the modules' settings and notes which modules this run starts.
    ///
    /// Called once from AppInstance::init(), after AppConfigs::RegisterAppConfigs().
    static void RegisterConfigs();

    /// @brief Loads the modules this run starts, in the order of the titles. One that fails gets an Info::error.
    static std::vector<std::unique_ptr<AppModule>> CreateRunning();

    /// @brief Whether the module was turned on when the app started, even if it then failed to load.
    static bool IsRunning(const QString& id);

    /// @brief Whether the module is turned on in the settings, i.e. runs after the next start.
    static bool IsEnabled(const QString& id);
    /// @brief Turns the module on or off for the next start.
    static void SetEnabled(const QString& id, bool bEnabled);

    /// @brief Key of a module's setting in the Settings config: `plugins.<id>.<name>`.
    static QString GetSettingKey(const QString& id, const QString& name);

    /// @brief Calls OnSettingChanged() of the running module the setting belongs to; does nothing for other settings.
    /// @param key Key in the Settings config.
    static void NotifySettingChanged(const QString& key);
};
