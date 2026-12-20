//
// Created by Stalker7274 on 07.11.2026.
//

#include "AppModule.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QJsonObject>
#include <QPluginLoader>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>

#include <QTomlUtils/QTomlUtils.h>

#include <algorithm>
#include <optional>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

#include "AppConfigs.h"

namespace
{
    bool IsValidName(const QString& name)
    {
        static const QRegularExpression validName(QStringLiteral("^[A-Za-z0-9]+$"));
        return validName.match(name).hasMatch();
    }

    QObject* LoadInstance(QPluginLoader& loader, const QFileInfo& file)
    {
#ifdef Q_OS_WIN
        const QString folder = QDir::toNativeSeparators(file.absolutePath());
        SetDllDirectoryW(reinterpret_cast<const wchar_t*>(folder.utf16()));
        QObject* instance = loader.instance();
        SetDllDirectoryW(nullptr);
        return instance;
#else
        Q_UNUSED(file)
        return loader.instance();
#endif
    }

    template <typename T>
    T* Load(const QString& path, const QString& expectedIid, QString& error)
    {
        const QFileInfo file(path);
        if (!file.exists())
        {
            error = QStringLiteral("There is no %1 in its folder.").arg(file.fileName());
            return nullptr;
        }

        QPluginLoader loader(path);
        const QString iid = loader.metaData().value(QLatin1String("IID")).toString();
        if (iid.section('/', 0, 0) != expectedIid.section('/', 0, 0))
        {
            error = QStringLiteral("%1 is not what a SoundLink plugin has under this name.").arg(file.fileName());
            return nullptr;
        }
        if (iid != expectedIid)
        {
            error = QStringLiteral("It is made for SoundLink %1, and this is %2.")
                        .arg(iid.section('/', 1), expectedIid.section('/', 1));
            return nullptr;
        }

        T* instance = qobject_cast<T*>(LoadInstance(loader, file));
        if (!instance)
        {
            error = loader.isLoaded()
                ? QStringLiteral("There is no plugin in %1.").arg(file.fileName())
                : loader.errorString().replace(QDir::toNativeSeparators(path), file.fileName());
        }
        return instance;
    }

    AppModule::Info ReadInfo(const QDir& folder)
    {
        const QString name = folder.dirName();
        AppModule::Info info;
        info.file = folder.filePath(name + QStringLiteral(".dll"));

        const auto* plugin = Load<ModuleMetaPlugin>(folder.filePath(name + QStringLiteral(".Meta.dll")),
            QStringLiteral(SOUNDLINK_META_IID), info.error);
        if (!plugin)
        {
            qWarning() << "[AppModule] Failed to load the description of" << name << info.error;
            info.id = name;
            info.title = name;
            info.icon = QStringLiteral("plugin");
            return info;
        }

        const ModuleMeta& meta = plugin->GetMeta();
        info.id = meta.GetDescription().id;
        info.title = meta.GetDescription().title;
        info.description = meta.GetDescription().description;
        info.icon = meta.GetDescription().icon;
        info.settings = meta.GetSettings();
        return info;
    }

    QList<AppModule::Info> ReadFolder()
    {
        QList<AppModule::Info> infos;
        const QDir root(AppConfigs::GetAppRoot() + QStringLiteral("/Mods"));
        for (const QString& name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        {
            const QDir folder(root.filePath(name));
            if (!IsValidName(name) || !folder.exists(name + QStringLiteral(".Meta.dll")))
            {
                qWarning() << "[AppModule] Not a SoundLink plugin:" << folder.path();
                continue;
            }

            const AppModule::Info info = ReadInfo(folder);
            if (!IsValidName(info.id))
            {
                qWarning() << "[AppModule] The id of a plugin must be letters and digits:" << folder.path() << info.id;
                continue;
            }

            const auto same = std::ranges::find(infos, info.id, &AppModule::Info::id);
            if (same == infos.end())
                infos.append(info);
            else
                qWarning() << "[AppModule] Two plugins with the id" << info.id << "- using" << same->file << "and not" << info.file;
        }
        std::ranges::sort(infos, [](const AppModule::Info& a, const AppModule::Info& b) {
            return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
        });
        return infos;
    }

    QList<AppModule::Info>& Infos()
    {
        static QList<AppModule::Info> infos = ReadFolder();
        return infos;
    }

    QSet<QString>& Running()
    {
        static QSet<QString> ids;
        return ids;
    }

    QHash<QString, QPointer<AppModule>>& Instances()
    {
        static QHash<QString, QPointer<AppModule>> instances;
        return instances;
    }

    QString EnabledKey(const QString& id)
    {
        return AppModule::GetSettingKey(id, QStringLiteral("enabled"));
    }

    void SetDefault(const QString& key, const QVariant& value)
    {
        switch (value.typeId())
        {
            case QMetaType::Bool:    QTomlUtils::SetDefaultValue(AppConfigs::Settings, key, value.toBool()); break;
            case QMetaType::Int:     QTomlUtils::SetDefaultValue(AppConfigs::Settings, key, value.toInt()); break;
            case QMetaType::Double:  QTomlUtils::SetDefaultValue(AppConfigs::Settings, key, value.toDouble()); break;
            case QMetaType::QString: QTomlUtils::SetDefaultValue(AppConfigs::Settings, key, value.toString()); break;
            default: qCritical() << "[AppModule] The default of" << key << "must be bool, int, double or QString"; break;
        }
    }

    template <typename T>
    void Copy(const QString& from, const QString& to)
    {
        if (const std::optional<T> value = QTomlUtils::FindPropertyValue<T>(AppConfigs::Settings, from))
            QTomlUtils::SetPropertyValue(AppConfigs::Settings, to, *value);
    }

    void MoveUserValue(const QString& from, const QString& to, int type)
    {
        if (from.isEmpty() || !QTomlUtils::IsOverridden(AppConfigs::Settings, from))
            return;

        if (!QTomlUtils::IsOverridden(AppConfigs::Settings, to))
        {
            if (type == QMetaType::Bool)
                Copy<bool>(from, to);
            else if (type == QMetaType::Int)
                Copy<int>(from, to);
            else if (type == QMetaType::Double)
                Copy<double>(from, to);
            else
                Copy<QString>(from, to);
        }
        QTomlUtils::ResetToDefault(AppConfigs::Settings, from);
    }

    void KeepWithinLimits(const QString& key, const ModuleSetting& setting)
    {
        if (setting.defaultValue.typeId() != QMetaType::Int)
            return;

        const int value = AppConfigs::GetInt(key, setting.defaultValue.toInt());
        const int allowed = static_cast<int>(qBound<double>(setting.GetMinimum(), value, setting.GetMaximum()));
        if (allowed != value)
            QTomlUtils::SetPropertyValue(AppConfigs::Settings, key, allowed);
    }
}

AppModule::AppModule() = default;

AppModule::~AppModule() = default;

void AppModule::OnSettingChanged(const ModuleSetting&)
{
}

const QList<AppModule::Info>& AppModule::GetInfos()
{
    return Infos();
}

void AppModule::RegisterConfigs()
{
    for (const Info& info : GetInfos())
    {
        SetDefault(EnabledKey(info.id), true);
        for (const ModuleSetting& setting : info.settings)
        {
            const QString key = GetSettingKey(info.id, setting.name);
            SetDefault(key, setting.defaultValue);
            MoveUserValue(setting.formerKey, key, setting.defaultValue.typeId());
            KeepWithinLimits(key, setting);
        }

        if (IsEnabled(info.id))
            Running().insert(info.id);
    }
}

std::vector<std::unique_ptr<AppModule>> AppModule::CreateRunning()
{
    std::vector<std::unique_ptr<AppModule>> modules;
    for (Info& info : Infos())
    {
        if (!IsRunning(info.id) || !info.error.isEmpty())
            continue;

        std::unique_ptr<AppModule> module(Load<AppModule>(info.file, QStringLiteral(SOUNDLINK_PLUGIN_IID), info.error));
        if (!module)
        {
            qWarning() << "[AppModule] Failed to load" << info.id << info.error;
            continue;
        }

        Instances().insert(info.id, module.get());
        modules.push_back(std::move(module));
    }
    return modules;
}

bool AppModule::IsRunning(const QString& id)
{
    return Running().contains(id);
}

bool AppModule::IsEnabled(const QString& id)
{
    return AppConfigs::GetBool(EnabledKey(id), true);
}

void AppModule::SetEnabled(const QString& id, bool bEnabled)
{
    QTomlUtils::SetPropertyValue(AppConfigs::Settings, EnabledKey(id), bEnabled);
}

QString AppModule::GetSettingKey(const QString& id, const QString& name)
{
    return QStringLiteral("plugins.%1.%2").arg(id, name);
}

void AppModule::NotifySettingChanged(const QString& key)
{
    for (const Info& info : GetInfos())
    {
        for (const ModuleSetting& setting : info.settings)
        {
            if (GetSettingKey(info.id, setting.name) != key)
                continue;

            if (AppModule* module = Instances().value(info.id))
                module->OnSettingChanged(setting);
            return;
        }
    }
}
