//
// Created by Stalker7274 on 07.11.2026.
//

#pragma once

#include <QList>
#include <QString>
#include <QVariant>

#include <memory>
#include <utility>
#include <vector>

class AppInstance;

/// @brief A setting a module shows on its page in Settings › Plugins.
///
/// Kept in the Settings config under AppModule::GetSettingKey(); the module reads it there. How it is edited follows
/// from the default: bool is a switch, double a slider, QString a choice (a folder if there are no choices).
struct ModuleSetting
{
    QString name; ///< Last part of the key; "enabled" is taken.
    QString title;
    QString description;
    QVariant defaultValue;

    double minimum = 0; ///< Slider only, as are maximum, step and unit.
    double maximum = 1;
    double step = 1;
    QString unit;

    QList<std::pair<QString, QString>> choices; ///< {stored value, shown title}; the first one is the default.

    QString formerKey; ///< Where the setting was before the module had it: a value the user set there moves here.
};

/// @brief An optional part of the app that a build option compiles in; the UI calls it a plugin.
///
/// The core never names a module. A module's sources are added to the target by its CMake option and register
/// the module with SOUNDLINK_REGISTER_MODULE; AppInstance creates every module the user has not turned off at the
/// end of init() and gives it the app, from which the module takes what it plugs into (main window, menu commands...).
/// Without the option nothing of the module is built, so nothing of it is left in the app.
///
/// Turning a module on or off only writes the setting: it takes effect when the app starts next time, so a module
/// never has to take back what it plugged in.
class AppModule
{
public:
    using Factory = std::unique_ptr<AppModule> (*)();

    /// @brief What the module tells about itself before it is created.
    struct Description
    {
        const char* id = "";          ///< Stable: the settings are kept under it. Letters and digits only.
        const char* title = "";       ///< UTF-8, as is the description.
        const char* description = "";
        const char* icon = "plugin";  ///< An IconImageProvider name.
        QList<ModuleSetting> (*settings)() = nullptr;
    };

    /// @brief A registered module as the settings and the UI see it.
    struct Info
    {
        QString id;
        QString title;
        QString description;
        QString icon;
        QList<ModuleSetting> settings;
    };

    virtual ~AppModule() = default;

    /// @brief Plugs the module into the app. Called once, when the main window exists.
    virtual void Start(AppInstance& app) = 0;

    /// @brief Adds a module to the build's list; used by SOUNDLINK_REGISTER_MODULE before main().
    static bool Register(const Description& description, Factory factory);

    /// @brief Every module built into this app, on or off, in the order of the titles.
    static const QList<Info>& GetInfos();

    /// @brief Registers the defaults of the modules' settings and notes which modules this run starts.
    ///
    /// Called once from AppInstance::init(), after AppConfigs::RegisterAppConfigs().
    static void RegisterConfigs();

    /// @brief Creates the modules this run starts, in the order of the titles.
    static std::vector<std::unique_ptr<AppModule>> CreateRunning();

    /// @brief Whether the module was turned on when the app started.
    static bool IsRunning(const QString& id);

    /// @brief Whether the module is turned on in the settings, i.e. runs after the next start.
    static bool IsEnabled(const QString& id);
    /// @brief Turns the module on or off for the next start.
    static void SetEnabled(const QString& id, bool bEnabled);

    /// @brief Key of a module's setting in the Settings config: `plugins.<id>.<name>`.
    static QString GetSettingKey(const QString& id, const QString& name);
};

/// @brief Registers a module class (default constructible, derived from AppModule) in its .cpp.
///
/// After the class come the fields of AppModule::Description:
/// @code
/// SOUNDLINK_REGISTER_MODULE(LyricsModule, .id = "lyrics", .title = "Lyrics", .description = "...")
/// @endcode
#define SOUNDLINK_REGISTER_MODULE(Type, ...)                                                                          \
    namespace                                                                                                         \
    {                                                                                                                 \
        const bool Type##Registered = AppModule::Register(AppModule::Description{__VA_ARGS__},                        \
            []() -> std::unique_ptr<AppModule> { return std::make_unique<Type>(); });                                 \
    }
