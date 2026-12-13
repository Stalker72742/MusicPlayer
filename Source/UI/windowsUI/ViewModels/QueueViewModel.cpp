#include "QueueViewModel.h"

#include <QJSEngine>
#include <QRandomGenerator>

#include <algorithm>
#include <utility>

#include "ArtistOnlineViewModel.h"
#include "Catalog/CatalogSubsystem.h"
#include "CatalogViewModel.h"
#include "Library/LibrarySubsystem.h"
#include "LibraryViewModel.h"
#include "Navigation.h"
#include "OnlinePageViewModel.h"
#include "Player/PlayerSubsystem.h"
#include "Playlists/PlaylistSubsystem.h"
#include "PlaylistsViewModel.h"
#include "Queue/QueueSubsystem.h"
#include "SearchViewModel.h"

namespace
{
    constexpr int RefreshDelayMs = 200;
    constexpr int MaxSuggestions = 7;

    TrackId ToId(const QVariant& value)
    {
        return TrackId{static_cast<quint32>(value.toInt())};
    }

    QList<TrackId> ToIds(const QVariantList& values)
    {
        QList<TrackId> ids;
        ids.reserve(values.size());
        for (const QVariant& value : values)
            ids.append(ToId(value));
        return ids;
    }

    QString Plural(qsizetype count, const QString& one)
    {
        return QStringLiteral("%1 %2%3").arg(count).arg(one, count == 1 ? QString() : QStringLiteral("s"));
    }

    QString LongTime(qint64 seconds)
    {
        const qint64 minutes = (seconds + 30) / 60;
        return minutes < 60 ? QStringLiteral("%1 min").arg(minutes)
                            : QStringLiteral("%1 h %2 min").arg(minutes / 60).arg(minutes % 60);
    }

    QString Hashed(const QStringList& tags, const QString& separator)
    {
        QStringList hashed;
        for (const QString& tag : tags)
            hashed.append(QLatin1Char('#') + tag);
        return hashed.join(separator);
    }

    TrackQueue::Where ToWhere(const QString& where)
    {
        return where == QStringLiteral("next")      ? TrackQueue::Where::Next
             : where == QStringLiteral("shuffle") ? TrackQueue::Where::Shuffle
                                                  : TrackQueue::Where::End;
    }

    QVariantMap KeyedSource(const QString& kind, const QString& key)
    {
        return {{"kind", kind}, {"key", key}};
    }
}

QueueModel::QueueModel(TrackQueue& queue, bool bDraft, QObject* parent)
    : QObject(parent)
    , queue(queue)
    , bDraft(bDraft)
    , nextModel(&queue)
    , rowsModel(&queue)
    , sourcesModel(queue)
{
    connect(&queue, &TrackQueue::tracksChanged, this, &QueueModel::RefreshTracks);
    connect(&queue, &TrackQueue::settingsChanged, this, [this] {
        sourcesModel.Refresh();
        emit settingsChanged();
    });
    if (!bDraft)
    {
        connect(&PlayerSubsystem::Get(), &PlayerSubsystem::currentTrackChanged, this, [this] {
            ++revision;
            emit tracksChanged();
        });
    }
    RefreshTracks();
}

void QueueModel::RefreshTracks()
{
    ++revision;
    nextModel.SetRows(queue.GetNext());
    rowsModel.SetRows(queue.GetRows());
    sourcesModel.Refresh();
    emit tracksChanged();
}

QString QueueModel::GetSummary() const
{
    const LibrarySubsystem& library = LibrarySubsystem::Get();
    qint64 seconds = 0;
    qsizetype byHand = 0;
    QSet<int> sources;
    const QList<TrackId> all = queue.GetAll();
    for (TrackId id : all)
    {
        const Track* track = library.FindTrack(id);
        seconds += track ? track->tags.durationMs / 1000 : 0;
        const int source = queue.GetSourceOf(id);
        if (source == 0)
            ++byHand;
        else
            sources.insert(source);
    }

    QStringList parts{Plural(all.size(), QStringLiteral("track")), LongTime(seconds)};
    QStringList from;
    if (!sources.isEmpty())
        from.append(QStringLiteral("from ") + Plural(sources.size(), QStringLiteral("source")));
    if (byHand > 0)
        from.append(QStringLiteral("%1 by hand").arg(byHand));
    if (!from.isEmpty())
        parts.append(from.join(QStringLiteral(" + ")));
    return parts.join(QStringLiteral(" · "));
}

void QueueModel::SetOrder(const QString& value)
{
    queue.SetOrder(value);
    queue.Rebuild();
}

void QueueModel::SetArtistGap(int value)
{
    queue.SetArtistGap(value);
    queue.Rebuild();
}

void QueueModel::SetSkipPlayedHours(int value)
{
    queue.SetSkipPlayedHours(value);
    queue.Rebuild();
}

void QueueModel::SetOnlineIncluded(bool bValue)
{
    queue.SetOnlineIncluded(bValue);
    queue.Rebuild();
}

bool QueueModel::contains(int trackId) const
{
    const TrackId id{static_cast<quint32>(trackId)};
    return queue.Contains(id) || (!bDraft && PlayerSubsystem::Get().GetCurrentTrack() == id);
}

QVariantList QueueModel::missing(const QVariantList& trackIds) const
{
    QVariantList result;
    for (const QVariant& id : trackIds)
    {
        if (!contains(id.toInt()))
            result.append(id);
    }
    return result;
}

int QueueModel::AddToQueue(const QList<TrackId>& tracks, const QueueSource* source, const QString& where)
{
    return bDraft ? queue.Add(tracks, source, ToWhere(where))
                  : QueueSubsystem::Get().Add(tracks, source, ToWhere(where));
}

int QueueModel::add(const QVariantList& trackIds, const QString& where)
{
    return AddToQueue(ToIds(trackIds), nullptr, where);
}

int QueueModel::addFrom(const QVariantMap& source, const QVariantList& trackIds, const QString& where)
{
    const QList<TrackId> picked = ToIds(trackIds);
    const QSet<TrackId> pickedSet(picked.cbegin(), picked.cend());

    QueueSource described = QueueViewModel::ToSource(source);
    const QList<TrackId> all = described.Resolve();
    const bool bPart = std::any_of(all.cbegin(), all.cend(),
        [&](TrackId id) { return !pickedSet.contains(id) && !contains(static_cast<int>(id.value)); });
    if (bPart)
    {
        described.bFixed = true;
        described.tracks = picked;
    }
    return AddToQueue(picked, &described, where);
}

int QueueModel::addSource(const QVariantMap& source)
{
    const QueueSource described = QueueViewModel::ToSource(source);
    const bool bInTurn = queue.GetOrder() == QStringLiteral("inTurn");
    return AddToQueue(described.Resolve(), &described, bInTurn ? QStringLiteral("end") : QStringLiteral("shuffle"));
}

int QueueModel::addArtistOf(int trackId)
{
    const QStringList keys =
        CatalogSubsystem::Get().GetKeysOf(CatalogKind::Artist, TrackId{static_cast<quint32>(trackId)});
    return keys.isEmpty() ? 0 : addSource(KeyedSource(QStringLiteral("artist"), keys.first()));
}

void QueueModel::exclude(const QString& tag)
{
    queue.Exclude(tag);
}

void QueueModel::removeSource(int sourceId)
{
    queue.RemoveSource(sourceId);
}

void QueueModel::removeTrack(int trackId)
{
    queue.Remove(TrackId{static_cast<quint32>(trackId)});
}

void QueueModel::moveRow(int from, int to)
{
    queue.MoveRow(from, to);
}

void QueueModel::playNext(int trackId)
{
    queue.PlayNext(TrackId{static_cast<quint32>(trackId)});
}

void QueueModel::clear()
{
    queue.Clear();
}

void QueueModel::clearNext()
{
    queue.ClearNext();
}

void QueueModel::clearRows()
{
    queue.ClearRows();
}

void QueueModel::shuffleRest()
{
    queue.ShuffleRows();
}

void QueueModel::remix()
{
    queue.Rebuild();
}

void QueueModel::jumpTo(int trackId)
{
    if (!bDraft)
        QueueSubsystem::Get().JumpTo(TrackId{static_cast<quint32>(trackId)});
}

QString QueueModel::saveAsPlaylist(const QString& name) const
{
    QList<TrackId> tracks = queue.GetAll();
    const TrackId playing = PlayerSubsystem::Get().GetCurrentTrack();
    if (!bDraft && playing.IsValid())
        tracks.prepend(playing);
    return PlaylistSubsystem::Get().CreateStatic(name, tracks);
}

QueueViewModel::QueueViewModel()
    : current(QueueSubsystem::Get().GetCurrent(), false, this)
    , draft(QueueSubsystem::Get().GetDraft(), true, this)
{
    connect(&QueueSubsystem::Get(), &QueueSubsystem::recipesChanged, this, &QueueViewModel::recipesChanged);

    refreshTimer.setSingleShot(true);
    refreshTimer.setInterval(RefreshDelayMs);
    connect(&refreshTimer, &QTimer::timeout, this, [this] {
        for (QueueListModel* list : {current.GetNext(), current.GetRows(), draft.GetNext(), draft.GetRows(), &foundModel})
            list->Refresh();
        RefreshTags();
    });
    connect(&LibrarySubsystem::Get(), &LibrarySubsystem::tracksChanged, this, [this] {
        if (!refreshTimer.isActive())
            refreshTimer.start();
    });
    RefreshTags();
}

QueueViewModel& QueueViewModel::Get()
{
    static QueueViewModel instance;
    return instance;
}

QueueViewModel* QueueViewModel::create(QQmlEngine*, QJSEngine*)
{
    QJSEngine::setObjectOwnership(&Get(), QJSEngine::CppOwnership);
    return &Get();
}

void QueueViewModel::RefreshTags()
{
    struct Tag
    {
        QString name;
        int count = 0;
    };

    QHash<QString, Tag> counted;
    for (const Track& track : LibrarySubsystem::Get().GetTracks())
    {
        if (!track.IsInLibrary())
            continue;

        for (const QString& label : track.user.labels)
        {
            Tag& tag = counted[label.toCaseFolded()];
            if (tag.name.isEmpty())
                tag.name = label;
            ++tag.count;
        }
    }

    QList<Tag> sorted = counted.values();
    std::sort(sorted.begin(), sorted.end(), [](const Tag& a, const Tag& b) {
        return a.count != b.count ? a.count > b.count : a.name.localeAwareCompare(b.name) < 0;
    });

    QVariantList fresh;
    for (const Tag& tag : std::as_const(sorted))
        fresh.append(QVariantMap{{"name", tag.name}, {"count", tag.count}});
    if (fresh == tags)
        return;

    tags = fresh;
    emit tagsChanged();
}

QStringList QueueViewModel::GetRecipes() const
{
    QStringList names;
    for (const QueueSubsystem::Recipe& recipe : QueueSubsystem::Get().GetRecipes())
        names.append(recipe.name);
    return names;
}

void QueueViewModel::playNext(const QVariantList& trackIds)
{
    current.add(trackIds, QStringLiteral("next"));
}

void QueueViewModel::addToQueue(const QVariantList& trackIds)
{
    current.add(trackIds, QStringLiteral("end"));
}

void QueueViewModel::playDraft()
{
    QueueSubsystem::Get().PlayDraft();
}

void QueueViewModel::saveRecipe(const QString& name, QueueModel* queue)
{
    if (queue && !name.isEmpty())
        QueueSubsystem::Get().SaveRecipe(name, queue->GetQueue());
}

void QueueViewModel::openRecipe(int index)
{
    QueueSubsystem::Get().OpenRecipe(index);
}

void QueueViewModel::removeRecipe(int index)
{
    QueueSubsystem::Get().RemoveRecipe(index);
}

QVariantList QueueViewModel::playlists() const
{
    QVariantList result;
    for (const Playlist& playlist : PlaylistSubsystem::Get().GetPlaylists())
    {
        const qsizetype count = PlaylistSubsystem::Get().Resolve(playlist.id).size();
        if (count > 0)
            result.append(QVariantMap{{"key", playlist.id}, {"name", playlist.name}, {"count", count}});
    }
    return result;
}

QVariantList QueueViewModel::artists(const QString& text, int limit) const
{
    QList<const CatalogEntry*> matches;
    for (const CatalogEntry& entry : CatalogSubsystem::Get().GetEntries(CatalogKind::Artist))
    {
        if (entry.name.contains(text, Qt::CaseInsensitive))
            matches.append(&entry);
    }
    std::stable_sort(matches.begin(), matches.end(),
        [](const CatalogEntry* a, const CatalogEntry* b) { return a->tracks.size() > b->tracks.size(); });

    QVariantList result;
    for (const CatalogEntry* entry : std::as_const(matches))
    {
        if (result.size() >= limit)
            break;
        result.append(QVariantMap{{"key", entry->key}, {"name", entry->name}, {"count", entry->tracks.size()}});
    }
    return result;
}

void QueueViewModel::findTracks(const QVariantMap& source)
{
    if (source.value(QStringLiteral("kind")) != QStringLiteral("tracks"))
    {
        foundModel.SetRows(ToSource(source).Resolve());
        return;
    }

    const QString text = source.value(QStringLiteral("text")).toString().trimmed();
    QList<TrackId> rows;
    for (const TrackData& track : LibraryViewModel::Get().GetTracks()->GetTracks())
    {
        if (text.isEmpty() || (track.title + QLatin1Char(' ') + track.artist).contains(text, Qt::CaseInsensitive))
            rows.append(TrackId{static_cast<quint32>(track.id)});
    }
    foundModel.SetRows(rows);
}

QVariantList QueueViewModel::pickRandom(const QVariantList& trackIds, int count) const
{
    QVariantList picked;
    std::sample(trackIds.cbegin(), trackIds.cend(), std::back_inserter(picked), count, *QRandomGenerator::global());
    return picked;
}

QVariantList QueueViewModel::suggestions(const QString& text) const
{
    const QString typed = text.trimmed();
    if (typed.isEmpty())
        return {};

    const bool bPlaylists = typed.startsWith(QStringLiteral("pl:"), Qt::CaseInsensitive);
    const bool bTags = typed.startsWith(QLatin1Char('#'));
    const bool bArtists = typed.startsWith(QLatin1Char('@'));
    const bool bAll = !bPlaylists && !bTags && !bArtists;
    const QString term = typed.mid(bPlaylists ? 3 : bAll ? 0 : 1).trimmed();

    QVariantList result;
    const auto offer = [&result](const QString& icon, const QString& name, const QString& detail, const QVariantMap& what) {
        QVariantMap item{{"icon", icon}, {"text", name}, {"detail", detail}};
        item.insert(what);
        result.append(item);
    };
    const auto countText = [](const QVariantMap& map) {
        return Plural(map.value(QStringLiteral("count")).toInt(), QStringLiteral("track"));
    };

    if (bAll || bPlaylists)
    {
        for (const QVariant& value : playlists())
        {
            const QVariantMap map = value.toMap();
            const QString name = map.value(QStringLiteral("name")).toString();
            if (name.contains(term, Qt::CaseInsensitive))
            {
                offer(QStringLiteral("list"), name, countText(map),
                    {{"source", KeyedSource(QStringLiteral("playlist"), map.value(QStringLiteral("key")).toString())}});
            }
        }
    }
    if (bAll || bTags)
    {
        for (const QVariant& value : tags)
        {
            const QVariantMap map = value.toMap();
            const QString name = map.value(QStringLiteral("name")).toString();
            if (name.contains(term, Qt::CaseInsensitive))
            {
                offer(QStringLiteral("tag"), QLatin1Char('#') + name, countText(map),
                    {{"source", QVariantMap{{"kind", QStringLiteral("tags")}, {"tags", QStringList{name}}}}});
            }
        }
    }
    if (bAll || bArtists)
    {
        for (const QVariant& value : artists(term, bAll ? 3 : MaxSuggestions))
        {
            const QVariantMap map = value.toMap();
            offer(QStringLiteral("artist"), map.value(QStringLiteral("name")).toString(), countText(map),
                {{"source", KeyedSource(QStringLiteral("artist"), map.value(QStringLiteral("key")).toString())}});
        }
    }
    if (bAll)
    {
        for (const TrackData& track : LibraryViewModel::Get().GetTracks()->GetTracks())
        {
            if (result.size() >= MaxSuggestions)
                break;
            if (track.title.contains(term, Qt::CaseInsensitive))
                offer(QStringLiteral("audio"), track.title, track.artist, {{"trackId", track.id}});
        }
    }
    return result.first(std::min<qsizetype>(result.size(), MaxSuggestions));
}

QueueSource QueueViewModel::ToSource(const QVariantMap& source)
{
    const QString kind = source.value(QStringLiteral("kind")).toString();
    const QString key = source.value(QStringLiteral("key")).toString();
    if (kind == QStringLiteral("playlist"))
        return DescribePlaylist(key);
    if (kind != QStringLiteral("tags"))
        return DescribeGroup(kind, key);

    QueueSource tagged;
    tagged.kind = kind;
    tagged.tags = source.value(QStringLiteral("tags")).toStringList();
    tagged.withoutTags = source.value(QStringLiteral("without")).toStringList();
    tagged.bMatchAll = source.value(QStringLiteral("matchAll")).toBool() && tagged.tags.size() > 1;

    QStringList sorted = tagged.tags;
    sorted.sort();
    QStringList sortedWithout = tagged.withoutTags;
    sortedWithout.sort();
    tagged.key = (sorted.join(tagged.bMatchAll ? QLatin1Char('+') : QLatin1Char('/')) + QLatin1Char('-')
                  + sortedWithout.join(QLatin1Char('/'))).toCaseFolded();

    tagged.name = Hashed(tagged.tags, tagged.bMatchAll ? QStringLiteral(" + ") : QStringLiteral(" / "));
    tagged.detail = tagged.tags.size() < 2 ? QStringLiteral("Tag")
                  : tagged.bMatchAll      ? QStringLiteral("All of the tags")
                                          : QStringLiteral("Any of the tags");
    if (!tagged.withoutTags.isEmpty())
        tagged.detail += QStringLiteral(" · without ") + Hashed(tagged.withoutTags, QStringLiteral(" "));
    return tagged;
}

QueueSource QueueViewModel::DescribePlaylist(const QString& id)
{
    const Playlist* playlist = PlaylistSubsystem::Get().Find(id);

    QueueSource source;
    source.kind = QStringLiteral("playlist");
    source.key = id;
    source.name = playlist ? playlist->name : QString();
    source.detail = playlist && playlist->IsSmart() ? QStringLiteral("Smart playlist") : QStringLiteral("Playlist");
    return source;
}

QueueSource QueueViewModel::DescribeGroup(const QString& kind, const QString& key)
{
    const auto catalogKind = ParseCatalogKind(kind);
    const CatalogEntry* entry = catalogKind ? CatalogSubsystem::Get().Find(*catalogKind, key) : nullptr;

    QueueSource source;
    source.kind = kind;
    source.key = key;
    source.name = entry ? entry->name : QString();
    source.detail = kind == QStringLiteral("album") ? QStringLiteral("Album")
                  : kind == QStringLiteral("genre") ? QStringLiteral("Genre")
                                                    : QStringLiteral("Artist");
    return source;
}

QueueSource QueueViewModel::DescribeList(TrackListModel* list)
{
    if (list == PlaylistsViewModel::Get().GetCurrentTracks())
        return DescribePlaylist(PlaylistsViewModel::Get().GetCurrentId());
    if (list == CatalogViewModel::Get().GetCurrentTracks())
        return DescribeGroup(Navigation::Get().GetCollectionKind(), Navigation::Get().GetCollectionKey());

    QueueSource source;
    source.kind = QStringLiteral("list");
    source.bFixed = true;
    for (const TrackData& track : list->GetTracks())
        source.tracks.append(TrackId{static_cast<quint32>(track.id)});

    const auto describe = [&source](const QString& key, const QString& name, const QString& detail) {
        source.key = key;
        source.name = name;
        source.detail = detail;
    };
    LibraryViewModel& library = LibraryViewModel::Get();
    if (list == library.GetTracks())
        describe(QStringLiteral("library"), QStringLiteral("My library"), QStringLiteral("All tracks"));
    else if (list == library.GetFavorites())
        describe(QStringLiteral("favorites"), QStringLiteral("Favorites"), QStringLiteral("Library"));
    else if (list == library.GetRecent())
        describe(QStringLiteral("recent"), QStringLiteral("Recently played"), QStringLiteral("Library"));
    else if (list == library.GetOnline())
        describe(QStringLiteral("online"), QStringLiteral("Saved from YouTube"), QStringLiteral("Library"));
    else if (list == SearchViewModel::Get().GetResults())
        describe(QStringLiteral("search"), SearchViewModel::Get().GetOnlineQuery(), QStringLiteral("YouTube search"));
    else if (list == ArtistOnlineViewModel::Get().GetTracks())
        describe(QStringLiteral("artistOnline"), CatalogViewModel::Get().GetCurrentName(), QStringLiteral("Only online"));
    else if (list == ArtistOnlineViewModel::Get().GetAppearsOn())
        describe(QStringLiteral("artistAppears"), CatalogViewModel::Get().GetCurrentName(), QStringLiteral("Appears on"));
    else if (list == OnlinePageViewModel::Get().GetTracks())
        describe(QStringLiteral("page"), OnlinePageViewModel::Get().GetTitle(), QStringLiteral("YouTube"));
    else
        describe(QStringLiteral("list"), QStringLiteral("Tracks"), QStringLiteral("List"));
    return source;
}
