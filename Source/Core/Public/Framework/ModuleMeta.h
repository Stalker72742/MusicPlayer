//
// Created by Stalker7274 on 18.12.2026.
//

#pragma once

#include <QList>
#include <QMetaEnum>
#include <QObject>
#include <QString>
#include <QVariant>

#include <concepts>
#include <limits>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

#include "AppConfigs.h"
#include "SoundLinkApi.h"

/// @brief Q_PLUGIN_METADATA of a description DLL. Holds the version of the app it is built for, see AppModule.
#define SOUNDLINK_META_IID "SoundLink.PluginMeta/" SOUNDLINK_API_VERSION

/// @brief Name of an enum value, which is what the config keeps. The enum has to be registered with Q_ENUM.
template <typename Enum>
    requires std::is_enum_v<Enum>
QString GetEnumName(Enum value)
{
    return QString::fromLatin1(QMetaEnum::fromType<Enum>().valueToKey(static_cast<int>(value)));
}

/// @brief One of the values a setting can be given: `{StatusText::Title, "Track title"}`, or `{"title", "Track title"}`
/// for a QString.
struct SettingChoice
{
    QString value; ///< What the config keeps.
    QString title; ///< What the user sees. Different for every choice of a setting.

    SettingChoice(const QString& value, const QString& title)
        : value(value)
        , title(title)
    {
    }

    template <typename Enum>
        requires std::is_enum_v<Enum>
    SettingChoice(Enum value, const QString& title)
        : SettingChoice(GetEnumName(value), title)
    {
    }
};

/// @brief How a setting of a module is shown on its page in Settings › Plugins.
///
/// How it is edited follows from the type of its SettingValue: bool is a switch, int a number field, double a slider,
/// an enum a choice, a QString a text field. A QString can also be a choice, with choices, or a folder, with bFolder.
struct ModuleSetting
{
    QString name; ///< Filled in by SOUNDLINK_SETTING(), as is defaultValue.
    QString title;
    QString description;
    QVariant defaultValue;

    std::optional<double> minimum; ///< Of a number, as is maximum. Left out: any int, or a slider from 0 to 1.
    std::optional<double> maximum;
    double step = 1; ///< Slider only.
    QString unit;    ///< Shown after a number.

    QList<SettingChoice> choices; ///< An enum without them offers all its values, AppName shown as "App name".

    bool bFolder = false; ///< The QString is a folder, picked in a dialog.

    QString formerKey; ///< Where the setting was before the module had it: a value the user set there moves here.

    /// @brief The lower limit, also when minimum is left out.
    double GetMinimum() const
    {
        return minimum.value_or(defaultValue.typeId() == QMetaType::Int ? std::numeric_limits<int>::min() : 0);
    }
    /// @brief The upper limit, also when maximum is left out.
    double GetMaximum() const
    {
        return maximum.value_or(defaultValue.typeId() == QMetaType::Int ? std::numeric_limits<int>::max() : 1);
    }
};

/// @brief What the app knows about a module without running it: its name and settings.
///
/// A module derives one class from it, in a header of its own:
/// @code
/// struct LyricsMeta final : ModuleMeta
/// {
///     Q_GADGET // Only for Q_ENUM. What follows it is private.
///
/// public:
///     enum class Provider { LrcLib, Genius, FilesOnly };
///     Q_ENUM(Provider)
///
///     LyricsMeta()
///         : ModuleMeta({.id = "lyrics", .title = "Lyrics", .description = "Shows the words of the song"})
///     {
///     }
///
///     // Anything worth knowing about the setting.
///     SOUNDLINK_SETTING(bool, followTrack, true, {
///         .title = "Follow the track",
///         .description = "Scroll with the music"});
///
///     SOUNDLINK_SETTING(int, fontSize, 14, {.title = "Font size", .minimum = 8, .maximum = 72, .unit = "px"});
///
///     SOUNDLINK_SETTING(Provider, provider, Provider::LrcLib, {
///         .title = "Provider",
///         .choices = {{Provider::LrcLib, "LRCLIB"}, {Provider::Genius, "Genius"}, {Provider::FilesOnly, "Files only"}}});
/// };
/// @endcode
/// The header goes into both DLLs of the module (see AppModule). The app reads the description from one; the other
/// keeps an object of the class and reads the settings with it: `if (meta.followTrack.Get())`. The values are in the
/// app's Settings config, so both see the same ones. A module that has to act on a change right away overrides
/// AppModule::OnSettingChanged().
class SOUNDLINK_API ModuleMeta
{
public:
    struct Description
    {
        QString id; ///< Letters and digits. The settings are kept under it, so it must not change.
        QString title;
        QString description;
        QString icon = QStringLiteral("plugin"); ///< A name from IconImageProvider.
    };

    explicit ModuleMeta(const Description& description);
    Q_DISABLE_COPY_MOVE(ModuleMeta)

    const Description& GetDescription() const { return description; }

    /// @brief The settings in the order they are declared.
    const QList<ModuleSetting>& GetSettings() const { return settings; }

    /// @brief Adds a setting; SettingValue does it for every SOUNDLINK_SETTING().
    /// @return The key of the setting in the Settings config.
    QString AddSetting(const QString& name, const QVariant& defaultValue, ModuleSetting setting);

    /// @brief A choice for every value of an enum, titled with its name split into words.
    static QList<SettingChoice> MakeChoices(const QMetaEnum& values);

protected:
    ~ModuleMeta() = default;

private:
    Description description;
    QList<ModuleSetting> settings;
};

/// @brief A setting of a module, declared with SOUNDLINK_SETTING(). The value itself is in the Settings config.
///
/// An enum is kept there by the names of its values: they can be reordered and renumbered, but not renamed.
template <typename T>
    requires std::same_as<T, bool> || std::same_as<T, int> || std::same_as<T, double> || std::same_as<T, QString>
        || std::is_enum_v<T>
class SettingValue
{
public:
    SettingValue(ModuleMeta& meta, const char* name, const T& defaultValue, ModuleSetting setting)
        : name(QString::fromLatin1(name))
        , defaultValue(defaultValue)
    {
        QVariant stored;
        if constexpr (std::is_enum_v<T>)
        {
            stored = GetEnumName(defaultValue);
            if (setting.choices.isEmpty())
                setting.choices = ModuleMeta::MakeChoices(QMetaEnum::fromType<T>());
        }
        else
        {
            stored = defaultValue;
        }
        key = meta.AddSetting(this->name, stored, std::move(setting));
    }

    /// @brief What the user chose, or the default.
    T Get() const
    {
        if constexpr (std::is_enum_v<T>)
        {
            bool bKnown = false;
            const int value = QMetaEnum::fromType<T>().keyToValue(AppConfigs::GetString(key).toLatin1().constData(), &bKnown);
            return bKnown ? static_cast<T>(value) : defaultValue;
        }
        else if constexpr (std::same_as<T, bool>)
            return AppConfigs::GetBool(key, defaultValue);
        else if constexpr (std::same_as<T, int>)
            return AppConfigs::GetInt(key, defaultValue);
        else if constexpr (std::same_as<T, double>)
            return AppConfigs::GetDouble(key, defaultValue);
        else
            return AppConfigs::GetString(key, defaultValue);
    }

    /// @brief The value the setting is declared with.
    const T& GetDefault() const { return defaultValue; }

    /// @brief Whether this is the setting AppModule::OnSettingChanged() was called for.
    bool Is(const ModuleSetting& setting) const { return setting.name == name; }

    /// @brief Key of the setting in the Settings config, `plugins.<id>.<name>`.
    const QString& GetKey() const { return key; }

private:
    QString name;
    QString key;
    T defaultValue;
};

/// @brief Declares a setting in a class derived from ModuleMeta: a SettingValue that is also listed in the settings.
///
/// The name of the variable is the name in the config. After the type (bool, int, double, QString or an enum registered
/// with Q_ENUM above the setting), the name and the default comes a ModuleSetting in braces.
#define SOUNDLINK_SETTING(Type, name, defaultValue, ...) \
    static_assert(std::string_view(#name) != "enabled", "the switch of the plugin itself is kept as \"enabled\""); \
    const SettingValue<Type> name{*this, #name, defaultValue, __VA_ARGS__}

/// @brief What a description DLL exports. soundlink_add_plugin() in CMakeLists.txt generates the class.
class SOUNDLINK_API ModuleMetaPlugin : public QObject
{
    Q_OBJECT

public:
    ModuleMetaPlugin();
    ~ModuleMetaPlugin() override;

    virtual const ModuleMeta& GetMeta() const = 0;
};
