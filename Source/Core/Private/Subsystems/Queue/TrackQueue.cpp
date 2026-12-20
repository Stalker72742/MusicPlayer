//
// Created by Stalker7274 on 13.12.2026.
//

#include "Queue/TrackQueue.h"

#include <QDateTime>
#include <QJsonArray>
#include <QRandomGenerator>

#include <algorithm>
#include <utility>

#include "Catalog/CatalogSubsystem.h"
#include "Library/LibrarySubsystem.h"
#include "Playlists/PlaylistSubsystem.h"

namespace
{
    const QString ExcludeKind = QStringLiteral("exclude");
    constexpr qsizetype ArtistLookahead = 200;

    bool IsPlayable(const Track* track)
    {
        return track && (track->IsOnline() || track->HasLocalFile());
    }

    bool HasLabel(const Track& track, const QString& label)
    {
        return track.user.labels.contains(label, Qt::CaseInsensitive);
    }

    QJsonArray IdsToJson(const QList<TrackId>& ids)
    {
        QJsonArray array;
        for (TrackId id : ids)
            array.append(static_cast<qint64>(id.value));
        return array;
    }

    TrackId IdFromJson(const QJsonValue& value, const std::function<TrackId(TrackId)>& mapId)
    {
        return mapId(TrackId{static_cast<quint32>(value.toInteger())});
    }

    QList<TrackId> IdsFromJson(const QJsonArray& array, const std::function<TrackId(TrackId)>& mapId)
    {
        QList<TrackId> ids;
        QSet<TrackId> seen;
        for (const QJsonValue& value : array)
        {
            const TrackId id = IdFromJson(value, mapId);
            if (id.IsValid() && !seen.contains(id))
            {
                seen.insert(id);
                ids.append(id);
            }
        }
        return ids;
    }

    QStringList StringsFromJson(const QJsonArray& array)
    {
        QStringList strings;
        for (const QJsonValue& value : array)
            strings.append(value.toString());
        return strings;
    }

    QSet<TrackId> ToSet(const QList<TrackId>& tracks)
    {
        return QSet<TrackId>(tracks.cbegin(), tracks.cend());
    }

    void Shuffle(QList<TrackId>& tracks)
    {
        std::shuffle(tracks.begin(), tracks.end(), *QRandomGenerator::global());
    }

    QList<TrackId> Join(const QList<QList<TrackId>>& groups)
    {
        QList<TrackId> all;
        for (const QList<TrackId>& group : groups)
            all.append(group);
        return all;
    }
}

QList<TrackId> QueueSource::Resolve() const
{
    const LibrarySubsystem& library = LibrarySubsystem::Get();

    if (bFixed)
    {
        QList<TrackId> found;
        for (TrackId id : tracks)
        {
            if (IsPlayable(library.FindTrack(id)))
                found.append(id);
        }
        return found;
    }

    if (kind == QStringLiteral("playlist"))
        return PlaylistSubsystem::Get().Resolve(key);

    if (kind == QStringLiteral("tags"))
    {
        QList<TrackId> found;
        for (const Track& track : library.GetTracks())
        {
            if (!track.IsInLibrary())
                continue;

            const auto has = [&track](const QString& tag) { return HasLabel(track, tag); };
            const bool bWanted = bMatchAll ? std::all_of(tags.cbegin(), tags.cend(), has)
                                           : std::any_of(tags.cbegin(), tags.cend(), has);
            if (bWanted && !std::any_of(withoutTags.cbegin(), withoutTags.cend(), has))
                found.append(track.id);
        }
        std::sort(found.begin(), found.end());
        return found;
    }

    if (const auto catalogKind = ParseCatalogKind(kind))
    {
        const CatalogEntry* entry = CatalogSubsystem::Get().Find(*catalogKind, key);
        return entry ? entry->tracks : QList<TrackId>{};
    }
    return {};
}

QJsonObject QueueSource::ToJson() const
{
    QJsonObject object{{"id", id}, {"kind", kind}, {"key", key}, {"name", name}, {"detail", detail}, {"total", total}};
    if (kind == QStringLiteral("tags"))
    {
        object["tags"] = QJsonArray::fromStringList(tags);
        object["withoutTags"] = QJsonArray::fromStringList(withoutTags);
        object["matchAll"] = bMatchAll;
    }
    if (bFixed)
        object["tracks"] = IdsToJson(tracks);
    return object;
}

QueueSource QueueSource::FromJson(const QJsonObject& object, const std::function<TrackId(TrackId)>& mapId)
{
    QueueSource source;
    source.id = object["id"].toInt();
    source.kind = object["kind"].toString();
    source.key = object["key"].toString();
    source.name = object["name"].toString();
    source.detail = object["detail"].toString();
    source.total = object["total"].toInt();
    source.tags = StringsFromJson(object["tags"].toArray());
    source.withoutTags = StringsFromJson(object["withoutTags"].toArray());
    source.bMatchAll = object["matchAll"].toBool();
    source.bFixed = object.contains("tracks");
    source.tracks = IdsFromJson(object["tracks"].toArray(), mapId);
    return source;
}

void TrackQueue::SetName(const QString& value)
{
    if (name == value)
        return;

    name = value;
    emit settingsChanged();
}

void TrackQueue::SetOrder(const QString& value)
{
    if (order == value)
        return;

    order = value;
    emit settingsChanged();
}

void TrackQueue::SetArtistGap(int value)
{
    if (artistGap == value)
        return;

    artistGap = value;
    emit settingsChanged();
}

void TrackQueue::SetSkipPlayedHours(int value)
{
    if (skipPlayedHours == value)
        return;

    skipPlayedHours = value;
    emit settingsChanged();
}

void TrackQueue::SetOnlineIncluded(bool bValue)
{
    if (bIncludeOnline == bValue)
        return;

    bIncludeOnline = bValue;
    emit settingsChanged();
}

void TrackQueue::SetStopAfter(int value)
{
    if (stopAfter == value)
        return;

    stopAfter = value;
    emit settingsChanged();
}

void TrackQueue::SetAtEnd(const QString& value)
{
    if (atEnd == value)
        return;

    atEnd = value;
    emit settingsChanged();
}

const QueueSource* TrackQueue::FindSource(int sourceId) const
{
    const auto found = std::find_if(sources.cbegin(), sources.cend(),
        [sourceId](const QueueSource& source) { return source.id == sourceId; });
    return found == sources.cend() ? nullptr : &*found;
}

void TrackQueue::SetSourceOf(TrackId track, int sourceId)
{
    if (FindSource(sourceId))
        sourceOf[track] = sourceId;
}

bool TrackQueue::IsExcluded(const Track& track) const
{
    return std::any_of(sources.cbegin(), sources.cend(),
        [&track](const QueueSource& source) { return source.kind == ExcludeKind && HasLabel(track, source.key); });
}

bool TrackQueue::IsWanted(TrackId id) const
{
    const Track* track = LibrarySubsystem::Get().FindTrack(id);
    if (!IsPlayable(track) || IsExcluded(*track) || (!bIncludeOnline && !track->HasLocalFile()))
        return false;

    return skipPlayedHours <= 0 || !track->stats.lastPlayed.isValid()
        || track->stats.lastPlayed.secsTo(QDateTime::currentDateTime()) >= skipPlayedHours * 3600;
}

void TrackQueue::ReindexMembers()
{
    members = ToSet(next).unite(ToSet(rows));
}

int TrackQueue::AddSource(const QueueSource& source)
{
    const auto same = std::find_if(sources.begin(), sources.end(),
        [&source](const QueueSource& other) { return other.kind == source.kind && other.key == source.key; });
    if (same == sources.end())
    {
        QueueSource added = source;
        added.id = ++lastSourceId;
        added.total = static_cast<int>(added.Resolve().size());
        sources.append(added);
        return added.id;
    }

    if (same->bFixed && source.bFixed)
    {
        const QSet<TrackId> known = ToSet(same->tracks);
        for (TrackId id : source.tracks)
        {
            if (!known.contains(id))
                same->tracks.append(id);
        }
    }
    else if (same->bFixed)
    {
        const int id = same->id;
        *same = source;
        same->id = id;
    }
    same->total = static_cast<int>(same->Resolve().size());
    return same->id;
}

int TrackQueue::Add(const QList<TrackId>& tracks, const QueueSource* source, Where where)
{
    const int sourceId = source ? AddSource(*source) : 0;

    const LibrarySubsystem& library = LibrarySubsystem::Get();
    const QSet<TrackId> alreadyNext = ToSet(next);
    QList<TrackId> fresh;
    QSet<TrackId> moved;
    for (TrackId id : tracks)
    {
        if (source ? !IsWanted(id) : !IsPlayable(library.FindTrack(id)))
            continue;

        removed.remove(id);
        if (!members.contains(id))
        {
            members.insert(id);
            sourceOf[id] = sourceId;
            fresh.append(id);
        }
        else if (where == Where::Next && !alreadyNext.contains(id) && !moved.contains(id) && !fresh.contains(id))
        {
            moved.insert(id);
            fresh.append(id);
        }
    }

    if (!moved.isEmpty())
        rows.removeIf([&moved](TrackId id) { return moved.contains(id); });

    if (where == Where::Next)
        next.append(fresh);
    else if (where == Where::End)
        rows.append(fresh);
    else if (!fresh.isEmpty())
        rows = ScatterInto(rows, fresh);

    if (source)
        emit settingsChanged();
    if (!fresh.isEmpty())
        emit tracksChanged();
    return static_cast<int>(fresh.size());
}

QList<TrackId> TrackQueue::ScatterInto(const QList<TrackId>& into, QList<TrackId> tracks)
{
    Shuffle(tracks);

    QList<TrackId> mixed;
    mixed.reserve(into.size() + tracks.size());
    qsizetype left = into.size();
    qsizetype added = tracks.size();
    while (left + added > 0)
    {
        if (QRandomGenerator::global()->bounded(static_cast<int>(left + added)) < added)
            mixed.append(tracks[tracks.size() - added--]);
        else
            mixed.append(into[into.size() - left--]);
    }
    return mixed;
}

void TrackQueue::Exclude(const QString& tag)
{
    const QString key = tag.trimmed();
    const bool bKnown = std::any_of(sources.cbegin(), sources.cend(), [&key](const QueueSource& source) {
        return source.kind == ExcludeKind && source.key.compare(key, Qt::CaseInsensitive) == 0;
    });
    if (key.isEmpty() || bKnown)
        return;

    const LibrarySubsystem& library = LibrarySubsystem::Get();
    const auto tagged = [&](TrackId id) {
        const Track* track = library.FindTrack(id);
        return track && HasLabel(*track, key);
    };
    const qsizetype dropped = rows.removeIf(tagged) + next.removeIf(tagged);
    ReindexMembers();

    QueueSource source;
    source.id = ++lastSourceId;
    source.kind = ExcludeKind;
    source.key = key;
    source.name = QLatin1Char('#') + key;
    source.detail = QStringLiteral("Kept out of the queue");
    source.total = static_cast<int>(dropped);
    sources.append(source);

    emit settingsChanged();
    if (dropped > 0)
        emit tracksChanged();
}

void TrackQueue::RemoveSource(int sourceId)
{
    const QueueSource* found = FindSource(sourceId);
    if (!found)
        return;

    const QueueSource source = *found;
    sources.removeIf([sourceId](const QueueSource& other) { return other.id == sourceId; });

    bool bChanged = false;
    if (source.kind == ExcludeKind)
    {
        const LibrarySubsystem& library = LibrarySubsystem::Get();
        QList<TrackId> back;
        for (const QueueSource& other : std::as_const(sources))
        {
            const QList<TrackId> tracks = other.Resolve();
            for (TrackId id : tracks)
            {
                const Track* track = library.FindTrack(id);
                if (!track || !HasLabel(*track, source.key) || members.contains(id) || removed.contains(id)
                    || heard.contains(id) || !IsWanted(id))
                {
                    continue;
                }
                members.insert(id);
                sourceOf[id] = other.id;
                back.append(id);
            }
        }
        bChanged = !back.isEmpty();
        if (bChanged)
            rows = ScatterInto(rows, back);
    }
    else
    {
        bChanged = rows.removeIf([&](TrackId id) { return sourceOf.value(id) == sourceId; }) > 0;
        sourceOf.removeIf([&](const auto& origin) { return origin.value() == sourceId; });
        ReindexMembers();
    }

    emit settingsChanged();
    if (bChanged)
        emit tracksChanged();
}

void TrackQueue::Remove(TrackId track)
{
    if (!members.remove(track))
        return;

    next.removeOne(track);
    rows.removeOne(track);
    removed.insert(track);
    emit tracksChanged();
}

void TrackQueue::MoveRow(int from, int to)
{
    if (from < 0 || from >= rows.size() || to < 0 || to >= rows.size() || from == to)
        return;

    rows.move(from, to);
    emit tracksChanged();
}

void TrackQueue::PlayNext(TrackId track)
{
    if (!rows.removeOne(track))
        return;

    next.append(track);
    emit tracksChanged();
}

void TrackQueue::ClearNext()
{
    SetTracks({}, rows);
}

void TrackQueue::ClearRows()
{
    SetTracks(next, {});
}

void TrackQueue::Clear()
{
    name.clear();
    sources.clear();
    sourceOf.clear();
    removed.clear();
    stopAfter = 0;
    emit settingsChanged();
    SetTracks({}, {});
}

void TrackQueue::ShuffleRows()
{
    Shuffle(rows);
    emit tracksChanged();
}

void TrackQueue::Rebuild()
{
    const LibrarySubsystem& library = LibrarySubsystem::Get();
    QSet<TrackId> taken = ToSet(next);
    QSet<TrackId> found;
    QList<QList<TrackId>> groups;

    for (QueueSource& source : sources)
    {
        if (source.kind == ExcludeKind)
            continue;

        const QList<TrackId> tracks = source.Resolve();
        source.total = static_cast<int>(tracks.size());
        found.unite(ToSet(tracks));

        QList<TrackId> group;
        for (TrackId id : tracks)
        {
            const bool bByHand = members.contains(id) && sourceOf.value(id) == 0;
            if (bByHand || taken.contains(id) || removed.contains(id) || heard.contains(id) || !IsWanted(id))
                continue;

            taken.insert(id);
            sourceOf[id] = source.id;
            group.append(id);
        }
        groups.append(group);
    }

    QList<TrackId> byHand;
    for (TrackId id : std::as_const(rows))
    {
        if (sourceOf.value(id) == 0 && !taken.contains(id) && IsPlayable(library.FindTrack(id)))
            byHand.append(id);
    }
    groups.append(byHand);

    for (QueueSource& source : sources)
    {
        if (source.kind != ExcludeKind)
            continue;

        source.total = static_cast<int>(std::count_if(found.cbegin(), found.cend(), [&](TrackId id) {
            const Track* track = library.FindTrack(id);
            return track && HasLabel(*track, source.key);
        }));
    }

    rows = Mix(std::move(groups));
    ReindexMembers();
    emit settingsChanged();
    emit tracksChanged();
}

QList<TrackId> TrackQueue::Mix(QList<QList<TrackId>> groups) const
{
    if (order == QStringLiteral("inTurn"))
        return Join(groups);

    if (order == QStringLiteral("shuffle"))
    {
        QList<TrackId> all = Join(groups);
        Shuffle(all);
        return SpreadArtists(all);
    }

    QList<std::pair<double, TrackId>> placed;
    for (QList<TrackId>& group : groups)
    {
        Shuffle(group);
        const double shift = QRandomGenerator::global()->generateDouble();
        for (qsizetype i = 0; i < group.size(); ++i)
            placed.append({(static_cast<double>(i) + shift) / static_cast<double>(group.size()), group[i]});
    }
    std::stable_sort(placed.begin(), placed.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

    QList<TrackId> mixed;
    mixed.reserve(placed.size());
    for (const auto& entry : std::as_const(placed))
        mixed.append(entry.second);
    return SpreadArtists(mixed);
}

QList<TrackId> TrackQueue::SpreadArtists(const QList<TrackId>& tracks) const
{
    if (artistGap <= 0 || tracks.size() < 3)
        return tracks;

    struct Item
    {
        TrackId id;
        QString artist;
    };

    const LibrarySubsystem& library = LibrarySubsystem::Get();
    QList<Item> window;
    qsizetype cursor = 0;

    QList<TrackId> spread;
    spread.reserve(tracks.size());
    QStringList recent;
    while (spread.size() < tracks.size())
    {
        for (; window.size() < ArtistLookahead && cursor < tracks.size(); ++cursor)
        {
            const Track* track = library.FindTrack(tracks[cursor]);
            const QStringList artists = track ? CatalogSubsystem::SplitArtists(track->tags.artist) : QStringList{};
            window.append({tracks[cursor], artists.isEmpty() ? QString() : CatalogSubsystem::MakeKey(artists.first())});
        }

        qsizetype best = 0;
        qsizetype bestAge = -1;
        for (qsizetype i = 0; i < window.size() && bestAge < artistGap; ++i)
        {
            const qsizetype at = window[i].artist.isEmpty() ? -1 : recent.lastIndexOf(window[i].artist);
            const qsizetype age = at < 0 ? artistGap : recent.size() - 1 - at;
            if (age > bestAge)
            {
                best = i;
                bestAge = age;
            }
        }

        const Item item = window.takeAt(best);
        spread.append(item.id);
        recent.append(item.artist);
        if (recent.size() > artistGap)
            recent.removeFirst();
    }
    return spread;
}

void TrackQueue::SetTracks(const QList<TrackId>& newNext, const QList<TrackId>& newRows)
{
    if (next == newNext && rows == newRows)
        return;

    next = newNext;
    rows = newRows;
    ReindexMembers();
    emit tracksChanged();
}

void TrackQueue::DropMissing()
{
    const LibrarySubsystem& library = LibrarySubsystem::Get();
    const auto missing = [&library](TrackId id) { return !IsPlayable(library.FindTrack(id)); };
    if (next.removeIf(missing) + rows.removeIf(missing) == 0)
        return;

    ReindexMembers();
    emit tracksChanged();
}

void TrackQueue::CopyFrom(const TrackQueue& other)
{
    name = other.name;
    next = other.next;
    rows = other.rows;
    members = other.members;
    sourceOf = other.sourceOf;
    sources = other.sources;
    lastSourceId = other.lastSourceId;
    removed = other.removed;
    heard = other.heard;
    order = other.order;
    artistGap = other.artistGap;
    skipPlayedHours = other.skipPlayedHours;
    bIncludeOnline = other.bIncludeOnline;
    stopAfter = other.stopAfter;
    atEnd = other.atEnd;
    emit settingsChanged();
    emit tracksChanged();
}

QSet<TrackId> TrackQueue::GetReferenced() const
{
    QSet<TrackId> referenced = members;
    for (const QueueSource& source : sources)
        referenced.unite(ToSet(source.tracks));
    return referenced;
}

QJsonObject TrackQueue::ToJson(bool bRecipe) const
{
    QJsonArray sourceArray;
    for (const QueueSource& source : sources)
        sourceArray.append(source.ToJson());

    QJsonObject object{{"name", name}, {"sources", sourceArray}, {"order", order}, {"artistGap", artistGap},
        {"skipPlayedHours", skipPlayedHours}, {"includeOnline", bIncludeOnline}, {"atEnd", atEnd}};
    if (bRecipe)
        return object;

    QJsonArray origins;
    for (TrackId id : GetAll())
        origins.append(sourceOf.value(id));

    object["next"] = IdsToJson(next);
    object["rows"] = IdsToJson(rows);
    object["origins"] = origins;
    object["removed"] = IdsToJson(QList<TrackId>(removed.cbegin(), removed.cend()));
    object["stopAfter"] = stopAfter;
    return object;
}

void TrackQueue::FromJson(const QJsonObject& object, const std::function<TrackId(TrackId)>& mapId)
{
    name = object["name"].toString();
    order = object["order"].toString(QStringLiteral("interleave"));
    artistGap = object["artistGap"].toInt(3);
    skipPlayedHours = object["skipPlayedHours"].toInt();
    bIncludeOnline = object["includeOnline"].toBool(true);
    atEnd = object["atEnd"].toString(QStringLiteral("refill"));
    stopAfter = object["stopAfter"].toInt();

    sources.clear();
    lastSourceId = 0;
    const QJsonArray sourceArray = object["sources"].toArray();
    for (const QJsonValue& value : sourceArray)
    {
        sources.append(QueueSource::FromJson(value.toObject(), mapId));
        lastSourceId = qMax(lastSourceId, sources.last().id);
    }

    const QJsonArray nextArray = object["next"].toArray();
    const QJsonArray rowArray = object["rows"].toArray();
    next = IdsFromJson(nextArray, mapId);
    rows = IdsFromJson(rowArray, mapId);
    const QSet<TrackId> first = ToSet(next);
    rows.removeIf([&first](TrackId id) { return first.contains(id); });
    ReindexMembers();

    sourceOf.clear();
    const QJsonArray origins = object["origins"].toArray();
    qsizetype place = 0;
    for (const QJsonArray& list : {nextArray, rowArray})
    {
        for (const QJsonValue& value : list)
        {
            const TrackId id = IdFromJson(value, mapId);
            const int origin = origins.at(place++).toInt();
            if (id.IsValid() && FindSource(origin))
                sourceOf[id] = origin;
        }
    }

    removed = ToSet(IdsFromJson(object["removed"].toArray(), mapId));
    heard.clear();

    emit settingsChanged();
    emit tracksChanged();
}
