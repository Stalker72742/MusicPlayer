#pragma once

#include <QAbstractListModel>
#include <QObject>
#include <QSortFilterProxyModel>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

/// @brief Every plugin in the Mods folder (see AppModule), by title.
class PluginListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by PluginsViewModel")

public:
    /// @brief Model roles.
    enum Roles
    {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        DescriptionRole,
        IconRole,
        EnabledRole,  ///< Turned on in the settings.
        PendingRole,  ///< Turned on or off since the app started.
        ModifiedRole, ///< Has settings that differ from their defaults.
        FailedRole    ///< Cannot run, see AppModule::Info::error.
    };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// @brief Tells the views that the state of the plugins changed.
    void Refresh();
};

/// @brief Plugins picked by text and state, for the list in Settings › Plugins.
class PluginFilter : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT

    /// @brief Looked for in the title, the description and the titles of the settings.
    Q_PROPERTY(QString text READ GetText WRITE SetText NOTIFY textChanged)
    Q_PROPERTY(State state READ GetState WRITE SetState NOTIFY stateChanged)

public:
    enum State
    {
        All,
        On,
        Off,
        Changed ///< Has settings that differ from their defaults.
    };
    Q_ENUM(State)

    explicit PluginFilter(QObject* parent = nullptr);

    QString GetText() const { return text; }
    void SetText(const QString& value);
    State GetState() const { return state; }
    void SetState(State value);

    /// @brief Row of a plugin, -1 if the filter hides it.
    Q_INVOKABLE int rowOf(const QString& id) const;

signals:
    void textChanged();
    void stateChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    QString text;
    State state = All;
};

/// @brief Settings › Plugins: the list, the plugin open next to it and the restart its switches ask for. QML singleton.
///
/// Switching a plugin takes effect after a restart (see AppModule), so the switches made in this run stay pending
/// until restart() or undoPending(). The plugins' own settings are rows of SettingsModel.
class PluginsViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(PluginListModel* plugins READ GetPlugins CONSTANT)
    Q_PROPERTY(int count READ GetCount CONSTANT)
    Q_PROPERTY(int enabledCount READ GetEnabledCount NOTIFY changed)
    /// @brief "Enabled 1 plugin, disabled 2"; empty when the running plugins match the switches.
    Q_PROPERTY(QString pendingText READ GetPendingText NOTIFY changed)

    /// @brief The open plugin; the first one to begin with.
    Q_PROPERTY(QString currentId READ GetCurrentId WRITE SetCurrentId NOTIFY currentChanged)
    Q_PROPERTY(QString currentTitle READ GetCurrentTitle NOTIFY currentChanged)
    Q_PROPERTY(QString currentDescription READ GetCurrentDescription NOTIFY currentChanged)
    Q_PROPERTY(QString currentIcon READ GetCurrentIcon NOTIFY currentChanged)
    /// @brief Why the plugin cannot run (AppModule::Info::error), empty if nothing is known to be wrong.
    Q_PROPERTY(QString currentError READ GetCurrentError NOTIFY currentChanged)
    /// @brief Id of the SettingsModel section with the plugin's settings.
    Q_PROPERTY(QString currentSection READ GetCurrentSection NOTIFY currentChanged)
    Q_PROPERTY(bool currentEnabled READ IsCurrentEnabled NOTIFY changed)
    Q_PROPERTY(bool currentPending READ IsCurrentPending NOTIFY changed)
    Q_PROPERTY(bool currentModified READ IsCurrentModified NOTIFY changed)

public:
    /// @brief The instance shared by C++ and QML.
    static PluginsViewModel& Get();
    /// @brief QML singleton factory; returns Get().
    static PluginsViewModel* create(QQmlEngine*, QJSEngine*);

    PluginListModel* GetPlugins() { return &pluginsModel; }
    int GetCount() const;
    int GetEnabledCount() const;
    QString GetPendingText() const;

    QString GetCurrentId() const { return currentId; }
    /// @brief Opens a plugin; an unknown id is ignored.
    void SetCurrentId(const QString& id);
    QString GetCurrentTitle() const;
    QString GetCurrentDescription() const;
    QString GetCurrentIcon() const;
    QString GetCurrentError() const;
    QString GetCurrentSection() const;
    bool IsCurrentEnabled() const;
    bool IsCurrentPending() const;
    bool IsCurrentModified() const;

    /// @brief Turns a plugin on or off for the next start.
    Q_INVOKABLE void setEnabled(const QString& id, bool bEnabled);
    /// @brief Puts the switches back to what runs now.
    Q_INVOKABLE void undoPending();
    /// @brief Restarts the app, which applies the switches.
    Q_INVOKABLE void restart();

    /// @brief Restores the defaults of a plugin's settings; its switch stays.
    Q_INVOKABLE void resetSettings(const QString& id);

    /// @brief Id of the plugin a settings key belongs to (`plugins.<id>` or `plugins.<id>.<name>`), empty if none.
    Q_INVOKABLE QString pluginOf(const QString& key) const;

signals:
    /// @brief The state of some plugin changed, or another plugin was opened.
    void changed();
    void currentChanged();

private:
    PluginsViewModel();

    void Refresh();

    PluginListModel pluginsModel;
    QString currentId;
};
