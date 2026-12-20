//
// Created by Stalker7274 on 13.12.2026.
//

#include "Queue/QueueSubsystem.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

#include "Library/LibrarySubsystem.h"
#include "Player/PlayerSubsystem.h"

namespace
{
    constexpr int SaveDelayMs = 1000;
    constexpr int StoreVersion = 1;

    const QString Refill = QStringLiteral("refill");
    const QString Stop = QStringLiteral("stop");
    const QString Repeat = QStringLiteral("repeat");

    void Shuffle(QList<TrackId>& tracks)
    {
        std::shuffle(tracks.begin(), tracks.end(), *QRandomGenerator::global());
    }

    TrackId SameId(TrackId id)
    {
        return id;
    }

    QJsonObject StreamToJson(const Track& track)
    {
        return {{"id", static_cast<qint64>(track.id.value)}, {"url", track.stream.pageUrl},
            {"title", track.tags.title}, {"artist", track.tags.artist}, {"album", track.tags.album},
            {"durationMs", track.tags.durationMs}, {"thumbnail", track.stream.thumbnailUrl},
            {"channel", track.stream.channelUrl}};
    }
}

SOUNDLINK_DEFINE_SUBSYSTEM(QueueSubsystem)

QueueSubsystem::QueueSubsystem()
{
    saveTimer.setSingleShot(true);
    saveTimer.setInterval(SaveDelayMs);
    connect(&saveTimer, &QTimer::timeout, this, &QueueSubsystem::Save);
}

void QueueSubsystem::Initialize()
{
    if (bInitialized)
        return;

    Load();
    bInitialized = true;

    PlayerSubsystem& player = PlayerSubsystem::Get();
    connect(&player, &PlayerSubsystem::currentTrackChanged, this, &QueueSubsystem::OnCurrentTrackChanged);
    connect(&player, &PlayerSubsystem::queueEnding, this, &QueueSubsystem::OnQueueEnding);
    connect(&player, &PlayerSubsystem::trackFinished, this, &QueueSubsystem::OnTrackFinished);
    connect(&player, &PlayerSubsystem::shuffleChanged, this, &QueueSubsystem::ApplyShuffle);
    connect(&player, &PlayerSubsystem::repeatChanged, this, &QueueSubsystem::OnRepeatChanged);

    connect(&current, &TrackQueue::tracksChanged, this, &QueueSubsystem::PushToPlayer);
    connect(&current, &TrackQueue::settingsChanged, this, &QueueSubsystem::ApplyAtEnd);

    connect(&LibrarySubsystem::Get(), &LibrarySubsystem::tracksChanged, this, [this] {
        current.DropMissing();
        draft.DropMissing();
    });

    const auto scheduleSave = [this] {
        if (!saveTimer.isActive())
            saveTimer.start();
    };
    for (TrackQueue* queue : {&current, &draft})
    {
        connect(queue, &TrackQueue::tracksChanged, this, scheduleSave);
        connect(queue, &TrackQueue::settingsChanged, this, scheduleSave);
    }
    connect(&player, &PlayerSubsystem::currentTrackChanged, this, scheduleSave);
    connect(this, &QueueSubsystem::recipesChanged, this, scheduleSave);

    OnRepeatChanged();
}

void QueueSubsystem::Deinitialize()
{
    saveTimer.stop();
    if (bInitialized)
        Save();
}

const QueueSource* QueueSubsystem::GetPlayingSource() const
{
    return current.FindSource(current.GetSourceOf(PlayerSubsystem::Get().GetCurrentTrack()));
}

void QueueSubsystem::Play(const QList<TrackId>& tracks, int index, const QueueSource& source)
{
    if (index < 0 || index >= tracks.size())
        return;

    PlayerSubsystem& player = PlayerSubsystem::Get();
    const TrackId chosen = tracks[index];

    QList<TrackId> list;
    QSet<TrackId> seen;
    for (TrackId id : tracks)
    {
        if (!seen.contains(id))
        {
            seen.insert(id);
            list.append(id);
        }
    }

    plainOrder = list;
    qsizetype place = list.indexOf(chosen);
    if (player.IsShuffle())
    {
        list.removeAt(place);
        Shuffle(list);
        list.prepend(chosen);
        place = 0;
    }

    {
        const QScopedValueRollback syncing(bSyncing, true);
        TrackQueue fresh;
        fresh.SetName(source.name);
        fresh.SetOrder(player.IsShuffle() ? QStringLiteral("shuffle") : QStringLiteral("inTurn"));
        fresh.SetAtEnd(player.GetRepeatMode() == PlayerSubsystem::RepeatMode::All ? Repeat : Stop);
        fresh.Add(list, &source, TrackQueue::Where::End);
        current.CopyFrom(fresh);
    }

    skippedHead = place;
    StartPlayer(list, static_cast<int>(place));
}

void QueueSubsystem::StartPlayer(const QList<TrackId>& list, int index)
{
    const QScopedValueRollback starting(bStarting, true);
    PlayerSubsystem::Get().PlayQueue(list, index);
}

int QueueSubsystem::Add(const QList<TrackId>& tracks, const QueueSource* source, TrackQueue::Where where)
{
    const TrackId playing = PlayerSubsystem::Get().GetCurrentTrack();

    QList<TrackId> wanted = tracks;
    wanted.removeAll(playing);

    const int added = current.Add(wanted, source, where);
    if (added > 0 && !playing.IsValid())
    {
        skippedHead = 0;
        plainOrder = current.GetAll();
        StartPlayer(plainOrder, 0);
    }
    return added;
}

void QueueSubsystem::PlayDraft()
{
    if (draft.IsEmpty())
        return;

    {
        const QScopedValueRollback syncing(bSyncing, true);
        current.CopyFrom(draft);
    }
    draft.CopyFrom(TrackQueue());

    skippedHead = 0;
    plainOrder = current.GetAll();
    StartPlayer(plainOrder, 0);
}

void QueueSubsystem::JumpTo(TrackId track)
{
    PlayerSubsystem& player = PlayerSubsystem::Get();
    const qsizetype index = player.GetQueue().indexOf(track, player.GetCurrentIndex() + 1);
    if (index >= 0)
        player.PlayAt(static_cast<int>(index));
}

void QueueSubsystem::PushToPlayer()
{
    if (bSyncing)
        return;

    PlayerSubsystem& player = PlayerSubsystem::Get();
    const int index = player.GetCurrentIndex();
    player.SetQueue(player.GetQueue().first(index + 1) + current.GetAll(), index);
}

void QueueSubsystem::PullFromPlayer()
{
    const PlayerSubsystem& player = PlayerSubsystem::Get();
    const QList<TrackId>& queue = player.GetQueue();
    const int index = player.GetCurrentIndex();

    skippedHead = qBound(qsizetype(0), skippedHead, qsizetype(qMax(index, 0)));
    current.SetHeard(queue.mid(skippedHead, index + 1 - skippedHead));

    const QSet<TrackId> byHand(current.GetNext().cbegin(), current.GetNext().cend());
    QList<TrackId> next;
    QList<TrackId> rows;
    QSet<TrackId> seen;
    for (qsizetype i = index + 1; i < queue.size(); ++i)
    {
        const TrackId id = queue[i];
        if (seen.contains(id))
            continue;

        seen.insert(id);
        if (rows.isEmpty() && byHand.contains(id))
            next.append(id);
        else
            rows.append(id);
    }

    const QScopedValueRollback syncing(bSyncing, true);
    current.SetTracks(next, rows);
}

void QueueSubsystem::OnCurrentTrackChanged()
{
    PullFromPlayer();

    if (!bStarting && current.GetStopAfter() > 1)
        current.SetStopAfter(current.GetStopAfter() - 1);
    PlayerSubsystem::Get().SetStopAfterCurrent(current.GetStopAfter() == 1);
}

void QueueSubsystem::OnTrackFinished()
{
    if (current.GetStopAfter() == 1)
        current.SetStopAfter(0);
}

void QueueSubsystem::OnQueueEnding()
{
    if (current.GetAtEnd() != Refill)
        return;

    PlayerSubsystem& player = PlayerSubsystem::Get();
    const TrackId playing = player.GetCurrentTrack();
    if (!playing.IsValid())
        return;

    {
        const QScopedValueRollback syncing(bSyncing, true);
        current.SetHeard({playing});
        current.Rebuild();
    }
    skippedHead = 0;
    player.SetQueue(QList<TrackId>{playing} + current.GetAll(), 0);
}

void QueueSubsystem::ApplyShuffle()
{
    PlayerSubsystem& player = PlayerSubsystem::Get();
    const QList<TrackId> queue = player.GetQueue();
    const int index = player.GetCurrentIndex();
    if (index < 0)
        return;

    QList<TrackId> rows = current.GetRows();
    QList<TrackId> played = queue.first(index + 1);
    if (player.IsShuffle())
    {
        plainOrder = queue;
        const QList<TrackId> head = queue.first(skippedHead);
        for (TrackId id : head)
        {
            if (!current.Contains(id) && id != queue[index])
                rows.append(id);
        }
        played = queue.mid(skippedHead, index + 1 - skippedHead);
        skippedHead = 0;
        Shuffle(rows);
    }
    else
    {
        QHash<TrackId, qsizetype> places;
        for (qsizetype i = 0; i < plainOrder.size(); ++i)
            places.insert(plainOrder[i], i);

        const qsizetype size = plainOrder.size();
        const qsizetype from = places.value(queue[index], 0);
        const auto placeOf = [&](TrackId id) {
            const auto place = places.constFind(id);
            return place == places.cend() ? size : (*place - from + size) % size;
        };
        std::stable_sort(rows.begin(), rows.end(), [&](TrackId a, TrackId b) { return placeOf(a) < placeOf(b); });
    }

    {
        const QScopedValueRollback syncing(bSyncing, true);
        current.SetTracks(current.GetNext(), rows);
    }
    player.SetQueue(played + current.GetAll(), static_cast<int>(played.size()) - 1);
}

void QueueSubsystem::ApplyAtEnd()
{
    PlayerSubsystem& player = PlayerSubsystem::Get();
    using Mode = PlayerSubsystem::RepeatMode;

    player.SetStopAfterCurrent(current.GetStopAfter() == 1);
    if (current.GetAtEnd() == Repeat && player.GetRepeatMode() == Mode::Off)
        player.SetRepeatMode(Mode::All);
    else if (current.GetAtEnd() != Repeat && player.GetRepeatMode() == Mode::All)
        player.SetRepeatMode(Mode::Off);
}

void QueueSubsystem::OnRepeatChanged()
{
    const PlayerSubsystem::RepeatMode mode = PlayerSubsystem::Get().GetRepeatMode();
    if (mode == PlayerSubsystem::RepeatMode::All)
        current.SetAtEnd(Repeat);
    else if (current.GetAtEnd() == Repeat)
        current.SetAtEnd(Stop);
}

void QueueSubsystem::SaveRecipe(const QString& name, const TrackQueue& queue)
{
    Recipe recipe{name, queue.ToJson(true)};
    recipe.definition["name"] = name;

    const auto same = std::find_if(recipes.begin(), recipes.end(),
        [&name](const Recipe& other) { return other.name == name; });
    if (same == recipes.end())
        recipes.append(recipe);
    else
        *same = recipe;
    emit recipesChanged();
}

void QueueSubsystem::RemoveRecipe(int index)
{
    if (index < 0 || index >= recipes.size())
        return;

    recipes.removeAt(index);
    emit recipesChanged();
}

void QueueSubsystem::OpenRecipe(int index)
{
    if (index < 0 || index >= recipes.size())
        return;

    draft.FromJson(recipes[index].definition, SameId);
    draft.Rebuild();
}

QSet<TrackId> QueueSubsystem::GetReferenced() const
{
    QSet<TrackId> referenced = current.GetReferenced().unite(draft.GetReferenced());
    for (const Recipe& recipe : recipes)
    {
        TrackQueue queue;
        queue.FromJson(recipe.definition, SameId);
        referenced.unite(queue.GetReferenced());
    }
    return referenced;
}

QString QueueSubsystem::GetStorePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/queue.json");
}

void QueueSubsystem::Load()
{
    QFile file(GetStorePath());
    if (!file.open(QIODevice::ReadOnly))
        return;

    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root["version"].toInt() != StoreVersion)
    {
        qWarning() << "[Queue] Ignoring" << file.fileName() << "of an unknown version";
        return;
    }

    LibrarySubsystem& library = LibrarySubsystem::Get();
    QHash<TrackId, TrackId> streams;
    const QJsonArray streamArray = root["streams"].toArray();
    for (const QJsonValue& value : streamArray)
    {
        const QJsonObject stream = value.toObject();
        TagsComponent tags;
        tags.title = stream["title"].toString();
        tags.artist = stream["artist"].toString();
        tags.album = stream["album"].toString();
        tags.durationMs = stream["durationMs"].toInteger();
        streams.insert(TrackId{static_cast<quint32>(stream["id"].toInteger())},
            library.AddOnlineTrack(stream["url"].toString(), tags, stream["thumbnail"].toString(),
                stream["channel"].toString()));
    }

    const auto mapId = [&](TrackId id) {
        const auto stream = streams.constFind(id);
        if (stream != streams.cend())
            return *stream;

        const Track* track = library.FindTrack(id);
        return track && !track->IsTransient() ? id : TrackId{};
    };

    current.FromJson(root["current"].toObject(), mapId);
    draft.FromJson(root["draft"].toObject(), mapId);
    const QJsonArray recipeArray = root["recipes"].toArray();
    for (const QJsonValue& value : recipeArray)
    {
        TrackQueue queue;
        queue.FromJson(value.toObject(), mapId);
        recipes.append({queue.GetName(), queue.ToJson(true)});
    }

    const TrackId playing = mapId(TrackId{static_cast<quint32>(root["playing"].toInteger())});
    QList<TrackId> list = current.GetAll();
    if (playing.IsValid())
    {
        current.SetSourceOf(playing, root["playingSource"].toInt());
        list.prepend(playing);
    }
    plainOrder = list;
    PlayerSubsystem::Get().CueQueue(list, 0);
    PullFromPlayer();
}

void QueueSubsystem::Save()
{
    const LibrarySubsystem& library = LibrarySubsystem::Get();
    const TrackId playing = PlayerSubsystem::Get().GetCurrentTrack();

    QSet<TrackId> referenced = GetReferenced();
    referenced.insert(playing);

    QJsonArray streams;
    for (TrackId id : std::as_const(referenced))
    {
        const Track* track = library.FindTrack(id);
        if (track && track->IsTransient())
            streams.append(StreamToJson(*track));
    }

    QJsonArray recipeArray;
    for (const Recipe& recipe : std::as_const(recipes))
        recipeArray.append(recipe.definition);

    const QJsonObject root{{"version", StoreVersion}, {"playing", static_cast<qint64>(playing.value)},
        {"playingSource", current.GetSourceOf(playing)}, {"current", current.ToJson()}, {"draft", draft.ToJson()},
        {"recipes", recipeArray}, {"streams", streams}};

    const QString path = GetStorePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
    {
        qWarning() << "[Queue] Cannot save:" << file.errorString();
        return;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    if (!file.commit())
        qWarning() << "[Queue] Cannot save:" << file.errorString();
}
