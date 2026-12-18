//
// Created by Stalker7274 on 07.11.2026.
//

#include "AppModule.h"

#include <QDebug>
#include <QSet>

#include <QTomlUtils/QTomlUtils.h>

#include <algorithm>
#include <optional>

#include "AppConfigs.h"

namespace
{
    struct Entry
    {
        AppModule::Description description;
        AppModule::Factory factory;
    };

    std::vector<Entry>& Registry()
    {
        static std::vector<Entry> entries;
        return entries;
    }

    QSet<QString>& Running()
    {
        static QSet<QString> ids;
        return ids;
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
            case QMetaType::Double:  QTomlUtils::SetDefaultValue(AppConfigs::Settings, key, value.toDouble()); break;
            case QMetaType::QString: QTomlUtils::SetDefaultValue(AppConfigs::Settings, key, value.toString()); break;
            default: qCritical() << "[AppModule] The default of" << key << "must be bool, double or QString"; break;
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
            else if (type == QMetaType::Double)
                Copy<double>(from, to);
            else
                Copy<QString>(from, to);
        }
        QTomlUtils::ResetToDefault(AppConfigs::Settings, from);
    }
}

bool AppModule::Register(const Description& description, Factory factory)
{
    Registry().push_back({description, factory});
    return true;
}

const QList<AppModule::Info>& AppModule::GetInfos()
{
    static const QList<Info> infos = []
    {
        QList<Info> result;
        for (const Entry& entry : Registry())
        {
            const Description& description = entry.description;
            result.append({QString::fromLatin1(description.id), QString::fromUtf8(description.title),
                QString::fromUtf8(description.description), QString::fromLatin1(description.icon),
                description.settings ? description.settings() : QList<ModuleSetting>{}});
        }
        std::ranges::sort(result, [](const Info& a, const Info& b) { return a.title.compare(b.title, Qt::CaseInsensitive) < 0; });
        return result;
    }();
    return infos;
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
        }

        if (IsEnabled(info.id))
            Running().insert(info.id);
    }
}

std::vector<std::unique_ptr<AppModule>> AppModule::CreateRunning()
{
    std::vector<std::unique_ptr<AppModule>> modules;
    for (const Info& info : GetInfos())
    {
        if (!IsRunning(info.id))
            continue;
        const auto entry = std::ranges::find_if(Registry(), [&info](const Entry& each) { return info.id == QLatin1String(each.description.id); });
        modules.push_back(entry->factory());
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
