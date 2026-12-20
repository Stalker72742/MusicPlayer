//
// Created by Stalker7274 on 18.12.2026.
//

#include "ModuleMeta.h"

#include <QRegularExpression>

#include "AppModule.h"

namespace
{
    QString MakeTitle(const QString& name)
    {
        static const QRegularExpression border(
            QStringLiteral("_|(?<=[a-z])(?=[A-Z])|(?<=[A-Z0-9])(?=[A-Z][a-z])"));

        QString title;
        for (const QString& word : name.split(border, Qt::SkipEmptyParts))
        {
            const bool bAbbreviation = word.size() > 1 && word == word.toUpper();
            if (title.isEmpty())
                title = word.left(1).toUpper() + word.mid(1);
            else
                title += QLatin1Char(' ') + (bAbbreviation ? word : word.toLower());
        }
        return title;
    }
}

ModuleMeta::ModuleMeta(const Description& description)
    : description(description)
{
}

QString ModuleMeta::AddSetting(const QString& name, const QVariant& defaultValue, ModuleSetting setting)
{
    setting.name = name;
    setting.defaultValue = defaultValue;
    settings.append(std::move(setting));
    return AppModule::GetSettingKey(description.id, name);
}

QList<SettingChoice> ModuleMeta::MakeChoices(const QMetaEnum& values)
{
    QList<SettingChoice> choices;
    for (int i = 0; i < values.keyCount(); ++i)
    {
        const QString name = QString::fromLatin1(values.key(i));
        choices.append({name, MakeTitle(name)});
    }
    return choices;
}

ModuleMetaPlugin::ModuleMetaPlugin() = default;

ModuleMetaPlugin::~ModuleMetaPlugin() = default;
