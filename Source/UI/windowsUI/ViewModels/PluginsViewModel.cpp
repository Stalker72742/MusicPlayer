#include "PluginsViewModel.h"

#include <QJSEngine>

#include <QTomlUtils/QTomlUtils.h>

#include <algorithm>

#include "AppConfigs.h"
#include "AppInstance.h"
#include "AppModule.h"
#include "SettingsCategories.h"
#include "SettingsModel.h"

namespace
{
    const AppModule::Info* Find(const QString& id)
    {
        const QList<AppModule::Info>& infos = AppModule::GetInfos();
        const auto found = std::ranges::find(infos, id, &AppModule::Info::id);
        return found == infos.end() ? nullptr : &*found;
    }

    bool IsPending(const QString& id)
    {
        return AppModule::IsEnabled(id) != AppModule::IsRunning(id);
    }

    bool IsModified(const AppModule::Info& info)
    {
        return std::ranges::any_of(info.settings, [&info](const ModuleSetting& setting) {
            return QTomlUtils::IsOverridden(AppConfigs::Settings, AppModule::GetSettingKey(info.id, setting.name));
        });
    }

    QString Plugins(int count)
    {
        return count == 1 ? QStringLiteral("1 plugin") : QStringLiteral("%1 plugins").arg(count);
    }
}

int PluginListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(AppModule::GetInfos().size());
}

QVariant PluginListModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
        return {};

    const AppModule::Info& info = AppModule::GetInfos().at(index.row());
    switch (role)
    {
        case IdRole:          return info.id;
        case TitleRole:       return info.title;
        case DescriptionRole: return info.description;
        case IconRole:        return info.icon;
        case EnabledRole:     return AppModule::IsEnabled(info.id);
        case PendingRole:     return IsPending(info.id);
        case ModifiedRole:    return IsModified(info);
        case FailedRole:      return !info.error.isEmpty();
        default:              return {};
    }
}

QHash<int, QByteArray> PluginListModel::roleNames() const
{
    return {
        {IdRole, "pluginId"},
        {TitleRole, "title"},
        {DescriptionRole, "description"},
        {IconRole, "iconName"},
        {EnabledRole, "pluginEnabled"},
        {PendingRole, "pending"},
        {ModifiedRole, "modified"},
        {FailedRole, "failed"},
    };
}

void PluginListModel::Refresh()
{
    if (rowCount() > 0)
        emit dataChanged(index(0), index(rowCount() - 1), {EnabledRole, PendingRole, ModifiedRole});
}

PluginFilter::PluginFilter(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    setSourceModel(PluginsViewModel::Get().GetPlugins());
}

void PluginFilter::SetText(const QString& value)
{
    if (text == value)
        return;

    text = value;
    invalidateRowsFilter();
    emit textChanged();
}

void PluginFilter::SetState(State value)
{
    if (state == value)
        return;

    state = value;
    invalidateRowsFilter();
    emit stateChanged();
}

int PluginFilter::rowOf(const QString& id) const
{
    for (int row = 0; row < rowCount(); ++row)
    {
        if (index(row, 0).data(PluginListModel::IdRole).toString() == id)
            return row;
    }
    return -1;
}

bool PluginFilter::filterAcceptsRow(int sourceRow, const QModelIndex&) const
{
    const AppModule::Info& info = AppModule::GetInfos().at(sourceRow);

    if ((state == On && !AppModule::IsEnabled(info.id)) || (state == Off && AppModule::IsEnabled(info.id))
        || (state == Changed && !IsModified(info)))
        return false;

    const QString needle = text.trimmed();
    return needle.isEmpty() || info.title.contains(needle, Qt::CaseInsensitive)
        || info.description.contains(needle, Qt::CaseInsensitive)
        || std::ranges::any_of(info.settings,
            [&needle](const ModuleSetting& setting) { return setting.title.contains(needle, Qt::CaseInsensitive); });
}

PluginsViewModel::PluginsViewModel()
{
    if (!AppModule::GetInfos().isEmpty())
        currentId = AppModule::GetInfos().first().id;

    connect(&SettingsModel::Get(), &SettingsModel::dataChanged, this, &PluginsViewModel::Refresh);
}

PluginsViewModel& PluginsViewModel::Get()
{
    static PluginsViewModel instance;
    return instance;
}

PluginsViewModel* PluginsViewModel::create(QQmlEngine*, QJSEngine*)
{
    QJSEngine::setObjectOwnership(&Get(), QJSEngine::CppOwnership);
    return &Get();
}

void PluginsViewModel::Refresh()
{
    pluginsModel.Refresh();
    emit changed();
}

int PluginsViewModel::GetCount() const
{
    return pluginsModel.rowCount();
}

int PluginsViewModel::GetEnabledCount() const
{
    return static_cast<int>(std::ranges::count_if(AppModule::GetInfos(), &AppModule::IsEnabled, &AppModule::Info::id));
}

QString PluginsViewModel::GetPendingText() const
{
    int enabled = 0;
    int disabled = 0;
    for (const AppModule::Info& info : AppModule::GetInfos())
    {
        if (IsPending(info.id))
            ++(AppModule::IsEnabled(info.id) ? enabled : disabled);
    }

    if (enabled > 0 && disabled > 0)
        return QStringLiteral("Enabled %1, disabled %2").arg(Plugins(enabled)).arg(disabled);
    if (enabled > 0)
        return QStringLiteral("Enabled ") + Plugins(enabled);
    if (disabled > 0)
        return QStringLiteral("Disabled ") + Plugins(disabled);
    return {};
}

void PluginsViewModel::SetCurrentId(const QString& id)
{
    if (currentId == id || !Find(id))
        return;

    currentId = id;
    emit currentChanged();
    emit changed();
}

QString PluginsViewModel::GetCurrentTitle() const
{
    const AppModule::Info* info = Find(currentId);
    return info ? info->title : QString();
}

QString PluginsViewModel::GetCurrentDescription() const
{
    const AppModule::Info* info = Find(currentId);
    return info ? info->description : QString();
}

QString PluginsViewModel::GetCurrentIcon() const
{
    const AppModule::Info* info = Find(currentId);
    return info ? info->icon : QString();
}

QString PluginsViewModel::GetCurrentError() const
{
    const AppModule::Info* info = Find(currentId);
    return info ? info->error : QString();
}

QString PluginsViewModel::GetCurrentSection() const
{
    return GetPluginSectionId(currentId);
}

bool PluginsViewModel::IsCurrentEnabled() const
{
    return AppModule::IsEnabled(currentId);
}

bool PluginsViewModel::IsCurrentPending() const
{
    return Find(currentId) && IsPending(currentId);
}

bool PluginsViewModel::IsCurrentModified() const
{
    const AppModule::Info* info = Find(currentId);
    return info && IsModified(*info);
}

void PluginsViewModel::setEnabled(const QString& id, bool bEnabled)
{
    if (!Find(id) || AppModule::IsEnabled(id) == bEnabled)
        return;

    AppModule::SetEnabled(id, bEnabled);
    Refresh();
}

void PluginsViewModel::undoPending()
{
    for (const AppModule::Info& info : AppModule::GetInfos())
    {
        if (IsPending(info.id))
            AppModule::SetEnabled(info.id, AppModule::IsRunning(info.id));
    }
    Refresh();
}

void PluginsViewModel::restart()
{
    if (AppInstance* app = AppInstance::getInstance())
        app->restart();
}

void PluginsViewModel::resetSettings(const QString& id)
{
    const AppModule::Info* info = Find(id);
    if (!info)
        return;

    for (const ModuleSetting& setting : info->settings)
        SettingsModel::Get().resetToDefault(AppModule::GetSettingKey(id, setting.name));
}

QString PluginsViewModel::pluginOf(const QString& key) const
{
    const QString id = key.startsWith(GetPluginSectionId({})) ? key.section(QLatin1Char('.'), 1, 1) : QString();
    return Find(id) ? id : QString();
}
