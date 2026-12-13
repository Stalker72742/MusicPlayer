#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "QueueListModel.h"

class QJSEngine;
class QQmlEngine;
class TrackListModel;

/// @brief A queue for QML: the one playing (QueueViewModel.current) or the one being put together (draft).
class QueueModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by QueueViewModel")

    Q_PROPERTY(bool draft READ IsDraft CONSTANT)
    Q_PROPERTY(QString name READ GetName WRITE SetName NOTIFY settingsChanged)
    /// @brief Put next by hand, plays before rows.
    Q_PROPERTY(QueueListModel* next READ GetNext CONSTANT)
    Q_PROPERTY(QueueListModel* rows READ GetRows CONSTANT)
    Q_PROPERTY(QueueSourceModel* sources READ GetSources CONSTANT)
    Q_PROPERTY(int count READ GetCount NOTIFY tracksChanged)
    /// @brief "48 tracks · 3 h 12 min · from 2 sources + 1 by hand".
    Q_PROPERTY(QString summary READ GetSummary NOTIFY tracksChanged)
    /// @brief Grows with every change of the tracks: bindings read it to ask contains() again.
    Q_PROPERTY(int revision READ GetRevision NOTIFY tracksChanged)

    /// @brief "interleave", "inTurn" or "shuffle". Setting a mixing option mixes the queue again.
    Q_PROPERTY(QString order READ GetOrder WRITE SetOrder NOTIFY settingsChanged)
    Q_PROPERTY(int artistGap READ GetArtistGap WRITE SetArtistGap NOTIFY settingsChanged)
    Q_PROPERTY(int skipPlayedHours READ GetSkipPlayedHours WRITE SetSkipPlayedHours NOTIFY settingsChanged)
    Q_PROPERTY(bool includeOnline READ IsOnlineIncluded WRITE SetOnlineIncluded NOTIFY settingsChanged)
    /// @brief Stops after this many tracks, the playing one included; 0 = off.
    Q_PROPERTY(int stopAfterTracks READ GetStopAfter WRITE SetStopAfter NOTIFY settingsChanged)
    /// @brief "refill", "stop" or "repeat".
    Q_PROPERTY(QString atEnd READ GetAtEnd WRITE SetAtEnd NOTIFY settingsChanged)

public:
    QueueModel(TrackQueue& queue, bool bDraft, QObject* parent);

    TrackQueue& GetQueue() const { return queue; }

    bool IsDraft() const { return bDraft; }
    QString GetName() const { return queue.GetName(); }
    void SetName(const QString& value) { queue.SetName(value); }
    QueueListModel* GetNext() { return &nextModel; }
    QueueListModel* GetRows() { return &rowsModel; }
    QueueSourceModel* GetSources() { return &sourcesModel; }
    int GetCount() const { return nextModel.GetCount() + rowsModel.GetCount(); }
    QString GetSummary() const;
    int GetRevision() const { return revision; }

    QString GetOrder() const { return queue.GetOrder(); }
    void SetOrder(const QString& value);
    int GetArtistGap() const { return queue.GetArtistGap(); }
    void SetArtistGap(int value);
    int GetSkipPlayedHours() const { return queue.GetSkipPlayedHours(); }
    void SetSkipPlayedHours(int value);
    bool IsOnlineIncluded() const { return queue.IsOnlineIncluded(); }
    void SetOnlineIncluded(bool bValue);
    int GetStopAfter() const { return queue.GetStopAfter(); }
    void SetStopAfter(int value) { queue.SetStopAfter(value); }
    QString GetAtEnd() const { return queue.GetAtEnd(); }
    void SetAtEnd(const QString& value) { queue.SetAtEnd(value); }

    /// @brief Waiting in this queue, or playing now.
    Q_INVOKABLE bool contains(int trackId) const;
    /// @brief The ids that are not in the queue yet.
    Q_INVOKABLE QVariantList missing(const QVariantList& trackIds) const;

    /// @brief Adds tracks by hand.
    /// @param where "next", "shuffle" or "end".
    /// @return How many were new.
    Q_INVOKABLE int add(const QVariantList& trackIds, const QString& where);
    /// @brief Adds tracks of a source, which stays linked to them. If some of its free tracks were not picked,
    ///        the source is only the picked ones.
    /// @param source See QueueViewModel::findTracks().
    Q_INVOKABLE int addFrom(const QVariantMap& source, const QVariantList& trackIds, const QString& where);
    /// @brief Adds everything of a source: at the end, or among the rest when the queue mixes its sources.
    Q_INVOKABLE int addSource(const QVariantMap& source);
    /// @brief Adds everything by the (first) artist of a track.
    Q_INVOKABLE int addArtistOf(int trackId);

    Q_INVOKABLE void exclude(const QString& tag);
    Q_INVOKABLE void removeSource(int sourceId);
    Q_INVOKABLE void removeTrack(int trackId);
    Q_INVOKABLE void moveRow(int from, int to);
    /// @brief Moves a row to the ones put next by hand.
    Q_INVOKABLE void playNext(int trackId);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void clearNext();
    Q_INVOKABLE void clearRows();
    Q_INVOKABLE void shuffleRest();
    /// @brief Mixes the tracks of the sources anew.
    Q_INVOKABLE void remix();

    /// @brief Plays a track of the queue now; the ones before it are left out.
    Q_INVOKABLE void jumpTo(int trackId);
    /// @brief Makes a playlist of the playing track and the queue. @return Its id.
    Q_INVOKABLE QString saveAsPlaylist(const QString& name) const;

signals:
    void tracksChanged();
    void settingsChanged();

private:
    void RefreshTracks();
    int AddToQueue(const QList<TrackId>& tracks, const QueueSource* source, const QString& where);

    TrackQueue& queue;
    bool bDraft;
    int revision = 0;
    QueueListModel nextModel;
    QueueListModel rowsModel;
    QueueSourceModel sourcesModel;
};

/// @brief The queues and what they can be built from: playlists, tags, artists, tracks and saved recipes.
class QueueViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QueueModel* current READ GetCurrent CONSTANT)
    Q_PROPERTY(QueueModel* draft READ GetDraft CONSTANT)
    /// @brief Names of the saved recipes.
    Q_PROPERTY(QStringList recipes READ GetRecipes NOTIFY recipesChanged)
    /// @brief Tags used in the library: maps with name and count, the most used first.
    Q_PROPERTY(QVariantList tags READ GetTags NOTIFY tagsChanged)
    /// @brief The tracks of the last findTracks().
    Q_PROPERTY(QueueListModel* found READ GetFound CONSTANT)

public:
    static QueueViewModel& Get();
    /// @brief QML engine hook returning the same instance.
    static QueueViewModel* create(QQmlEngine*, QJSEngine*);

    QueueModel* GetCurrent() { return &current; }
    QueueModel* GetDraft() { return &draft; }
    QStringList GetRecipes() const;
    QVariantList GetTags() const { return tags; }
    QueueListModel* GetFound() { return &foundModel; }

    /// @brief Puts the tracks after the playing one.
    Q_INVOKABLE void playNext(const QVariantList& trackIds);
    /// @brief Puts the tracks at the end of the current queue.
    Q_INVOKABLE void addToQueue(const QVariantList& trackIds);
    /// @brief The draft becomes the current queue and plays.
    Q_INVOKABLE void playDraft();

    Q_INVOKABLE void saveRecipe(const QString& name, QueueModel* queue);
    Q_INVOKABLE void openRecipe(int index);
    Q_INVOKABLE void removeRecipe(int index);

    /// @brief Playlists with tracks: maps with key, name and count.
    Q_INVOKABLE QVariantList playlists() const;
    /// @brief Artists whose name contains the text: maps with key, name and count, the biggest first.
    Q_INVOKABLE QVariantList artists(const QString& text, int limit) const;
    /// @brief Fills found with the tracks of a source.
    /// @param source kind "playlist" or "artist" with key; "tags" with tags, without (lists) and matchAll;
    ///        "tracks" with text: the library filtered by title and artist.
    Q_INVOKABLE void findTracks(const QVariantMap& source);
    Q_INVOKABLE QVariantList pickRandom(const QVariantList& trackIds, int count) const;
    /// @brief What typed text can add: maps with icon, text, detail and either source or trackId.
    ///        "pl:" looks for playlists only, "#" for tags, "@" for artists.
    Q_INVOKABLE QVariantList suggestions(const QString& text) const;

    /// @brief The source a map from QML describes.
    static QueueSource ToSource(const QVariantMap& source);
    /// @brief What a list on screen is, for the queue played from it.
    static QueueSource DescribeList(TrackListModel* list);
    static QueueSource DescribePlaylist(const QString& id);
    static QueueSource DescribeGroup(const QString& kind, const QString& key);

signals:
    void recipesChanged();
    void tagsChanged();

private:
    QueueViewModel();

    void RefreshTags();

    QueueModel current;
    QueueModel draft;
    QueueListModel foundModel;
    QVariantList tags;
    QTimer refreshTimer;
};
