//
// Created by Stalker7274 on 13.12.2026.
//

#pragma once

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>

#include "Library/Track.h"
#include "SoundLinkApi.h"

/// @brief Where tracks of a queue come from.
///
/// A source stays a definition: a playlist, tags or an artist are looked up again whenever the queue is rebuilt.
/// Only a source with bFixed (a list played from a screen, tracks picked from a playlist) keeps its own tracks.
struct SOUNDLINK_API QueueSource
{
    /// @brief Unique in its queue, from 1; 0 stands for tracks added by hand.
    int id = 0;
    /// @brief `"playlist"`, `"tags"`, `"artist"`, `"album"`, `"genre"`, `"list"` or `"exclude"`.
    QString kind;
    /// @brief Playlist id, catalog key or the excluded tag; for tags and lists it only tells sources apart.
    QString key;
    QString name;
    QString detail; ///< Second line in the UI.

    QStringList tags;       ///< kind "tags": the wanted tags.
    QStringList withoutTags; ///< kind "tags": tracks with any of these are left out.
    bool bMatchAll = false; ///< kind "tags": all of the tags, otherwise any.

    bool bFixed = false;
    QList<TrackId> tracks; ///< With bFixed.

    int total = 0; ///< Tracks found at the last look; for "exclude", how many it took out.

    /// @brief The tracks of the source now, in its own order.
    QList<TrackId> Resolve() const;

    /// @brief Definitions; ids of transient tracks are the caller's to save.
    QJsonObject ToJson() const;
    /// @param mapId Turns a stored id into the id of this run (invalid: the track is gone).
    static QueueSource FromJson(const QJsonObject& object, const std::function<TrackId(TrackId)>& mapId);
};

/// @brief A temporary playlist: tracks still to play, what they come from and how they are mixed.
///
/// Two lists: tracks put next by hand (never reshuffled, always first), then the rest. A track is in the queue once.
class SOUNDLINK_API TrackQueue : public QObject
{
    Q_OBJECT

public:
    /// @brief Where Add() puts tracks.
    enum class Where
    {
        Next,    ///< After the other tracks put next by hand.
        Shuffle, ///< At random places among the rest.
        End      ///< After everything.
    };

    using QObject::QObject;

    const QString& GetName() const { return name; }
    void SetName(const QString& value);

    /// @brief Tracks put next by hand.
    const QList<TrackId>& GetNext() const { return next; }
    /// @brief The rest, in playing order.
    const QList<TrackId>& GetRows() const { return rows; }
    /// @brief GetNext() and GetRows() together.
    QList<TrackId> GetAll() const { return next + rows; }
    const QList<QueueSource>& GetSources() const { return sources; }
    /// @brief Id of the source a track came from; 0 for one added by hand.
    int GetSourceOf(TrackId track) const { return sourceOf.value(track); }
    /// @brief Remembers the source of a track that has already left the queue, e.g. of the playing one after a restart.
    void SetSourceOf(TrackId track, int sourceId);
    /// @brief The source with this id, or nullptr.
    const QueueSource* FindSource(int sourceId) const;
    bool Contains(TrackId track) const { return members.contains(track); }
    bool IsEmpty() const { return members.isEmpty(); }

    /// @brief `"interleave"`, `"inTurn"` or `"shuffle"`: how Rebuild() mixes the sources.
    const QString& GetOrder() const { return order; }
    /// @brief Tracks between two of one artist, where that is possible; 0 is off.
    int GetArtistGap() const { return artistGap; }
    /// @brief Rebuild() leaves out tracks played in the last hours; 0 is off.
    int GetSkipPlayedHours() const { return skipPlayedHours; }
    /// @brief Whether Rebuild() takes tracks without a local file.
    bool IsOnlineIncluded() const { return bIncludeOnline; }
    /// @brief Playback stops after this many more tracks; 0 is off.
    int GetStopAfter() const { return stopAfter; }
    /// @brief `"refill"`, `"stop"` or `"repeat"`.
    const QString& GetAtEnd() const { return atEnd; }

    void SetOrder(const QString& value);
    void SetArtistGap(int value);
    void SetSkipPlayedHours(int value);
    void SetOnlineIncluded(bool bValue);
    void SetStopAfter(int value);
    void SetAtEnd(const QString& value);

    /// @brief Adds tracks, skipping those already queued (Where::Next moves them).
    ///
    /// Tracks of a source also pass the options and the "exclude" sources; those added by hand always get in.
    /// @param source Null for tracks added by hand. A source of the same kind and key grows instead of appearing twice.
    /// @return How many were added.
    int Add(const QList<TrackId>& tracks, const QueueSource* source, Where where);

    /// @brief Takes the tracks with the tag out and keeps them out.
    void Exclude(const QString& tag);

    /// @brief The tracks of a source leave with it, except those put next by hand.
    void RemoveSource(int sourceId);

    /// @brief Takes a track out; Rebuild() does not bring it back.
    void Remove(TrackId track);
    /// @brief Moves a row of GetRows().
    void MoveRow(int from, int to);
    /// @brief Moves a track to the end of GetNext().
    void PlayNext(TrackId track);
    void ClearNext();
    void ClearRows();
    /// @brief Empties the queue and forgets its sources and name.
    void Clear();

    void ShuffleRows();
    /// @brief Looks the sources up again and mixes everything but GetNext() anew.
    ///
    /// Tracks added by hand stay; tracks removed by hand and those in `heard` do not come back.
    void Rebuild();

    /// @brief Tracks Rebuild() leaves out because this queue has already played them.
    void SetHeard(const QList<TrackId>& tracks) { heard = QSet<TrackId>(tracks.cbegin(), tracks.cend()); }

    /// @brief Replaces both lists at once; tracks keep the sources they are known to come from.
    void SetTracks(const QList<TrackId>& newNext, const QList<TrackId>& newRows);

    /// @brief Forgets tracks that cannot be played any more.
    void DropMissing();

    /// @brief Becomes a copy of another queue.
    void CopyFrom(const TrackQueue& other);

    /// @brief Every track the queue refers to, its sources' own ones too.
    QSet<TrackId> GetReferenced() const;

    /// @param bRecipe Only the name, the sources and the mixing.
    QJsonObject ToJson(bool bRecipe = false) const;
    void FromJson(const QJsonObject& object, const std::function<TrackId(TrackId)>& mapId);

signals:
    /// @brief The tracks changed.
    void tracksChanged();
    /// @brief The name, the sources or an option changed.
    void settingsChanged();

private:
    bool IsExcluded(const Track& track) const;
    /// Whether the options let a track of a source in.
    bool IsWanted(TrackId id) const;
    /// Adds a source or extends the same one; returns its id.
    int AddSource(const QueueSource& source);
    static QList<TrackId> ScatterInto(const QList<TrackId>& into, QList<TrackId> tracks);
    /// The order a Rebuild() gives to the tracks of each source.
    QList<TrackId> Mix(QList<QList<TrackId>> groups) const;
    QList<TrackId> SpreadArtists(const QList<TrackId>& tracks) const;
    void ReindexMembers();

    QString name;
    QList<TrackId> next;
    QList<TrackId> rows;
    QSet<TrackId> members;
    QHash<TrackId, int> sourceOf;
    QList<QueueSource> sources;
    int lastSourceId = 0;

    /// Removed by hand.
    QSet<TrackId> removed;
    QSet<TrackId> heard;

    QString order = QStringLiteral("interleave");
    int artistGap = 3;
    int skipPlayedHours = 0;
    bool bIncludeOnline = true;
    int stopAfter = 0;
    QString atEnd = QStringLiteral("refill");
};
