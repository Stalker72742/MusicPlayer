#include "ArtistOnlineViewModel.h"

#include <QJSEngine>
#include <QRegularExpression>

#include <algorithm>

#include <QTomlUtils/QTomlUtils.h>

#include "AppConfigs.h"
#include "Catalog/ArtworkSubsystem.h"
#include "Catalog/CatalogSubsystem.h"
#include "CatalogViewModel.h"
#include "DownloadsViewModel.h"
#include "Library/LibrarySubsystem.h"
#include "LibraryViewModel.h"
#include "Navigation.h"
#include "Online/OnlineSubsystem.h"
#include "OnlinePageViewModel.h"

namespace
{
    constexpr int RebuildDelayMs = 100;

    QString TracksText(qsizetype count)
    {
        return count == 1 ? QStringLiteral("1 track") : QStringLiteral("%1 tracks").arg(count);
    }
}

ArtistOnlineViewModel::ArtistOnlineViewModel()
{
    bEnabled = AppConfigs::GetBool(AppConfigs::SettingsKeys::ArtistOnlineLookup);

    rebuildTimer.setSingleShot(true);
    rebuildTimer.setInterval(RebuildDelayMs);
    connect(&rebuildTimer, &QTimer::timeout, this, &ArtistOnlineViewModel::Rebuild);

    const auto rebuildLater = [this] {
        if (!artistKey.isEmpty())
            rebuildTimer.start();
    };
    connect(&LibrarySubsystem::Get(), &LibrarySubsystem::tracksChanged, this, rebuildLater);
    connect(&CatalogSubsystem::Get(), &CatalogSubsystem::catalogChanged, this, rebuildLater);
    connect(&ArtworkSubsystem::Get(), &ArtworkSubsystem::imagesChanged, this, rebuildLater);

    connect(&Navigation::Get(), &Navigation::collectionChanged, this, &ArtistOnlineViewModel::Follow);
    connect(&Navigation::Get(), &Navigation::pageChanged, this, &ArtistOnlineViewModel::Follow);
    QMetaObject::invokeMethod(this, &ArtistOnlineViewModel::Follow, Qt::QueuedConnection);
}

ArtistOnlineViewModel& ArtistOnlineViewModel::Get()
{
    static ArtistOnlineViewModel instance;
    return instance;
}

ArtistOnlineViewModel* ArtistOnlineViewModel::create(QQmlEngine*, QJSEngine*)
{
    QJSEngine::setObjectOwnership(&Get(), QJSEngine::CppOwnership);
    return &Get();
}

QString ArtistOnlineViewModel::Normalize(const QString& text)
{
    static const QRegularExpression notes(
        QStringLiteral(R"([\(\[][^\)\]]*\b(?:official|video|audio|lyrics?|visuali[sz]er|remaster(?:ed)?|hd|hq|feat|ft)\b[^\)\]]*[\)\]])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression other(QStringLiteral(R"([^\p{L}\p{N}]+)"));

    QString cleaned = text;
    cleaned.remove(notes);
    cleaned = cleaned.toCaseFolded();
    const QString letters = QString(cleaned).remove(other);
    return letters.isEmpty() ? cleaned.simplified() : letters;
}

bool ArtistOnlineViewModel::IsCredited(const QString& title, const QString& name)
{
    static const QRegularExpression brackets(QStringLiteral(R"([\(\[]([^\)\]]*)[\)\]])"));

    for (const QRegularExpressionMatch& match : brackets.globalMatch(title))
    {
        if (Normalize(match.captured(1)).contains(name))
            return true;
    }
    return false;
}

const CatalogEntry* ArtistOnlineViewModel::FindArtist(const QString& key, const QString& name)
{
    const CatalogSubsystem& catalog = CatalogSubsystem::Get();
    if (const CatalogEntry* entry = catalog.Find(CatalogKind::Artist, key))
        return entry;
    if (name.isEmpty())
        return nullptr;

    const QString wanted = Normalize(name);
    const QList<CatalogEntry>& entries = catalog.GetEntries(CatalogKind::Artist);
    const auto same = std::find_if(entries.cbegin(), entries.cend(),
        [&wanted](const CatalogEntry& entry) { return Normalize(entry.name) == wanted; });
    return same == entries.cend() ? nullptr : &*same;
}

void ArtistOnlineViewModel::open(const QString& name, const QString& newChannelUrl, const QString& imageUrl)
{
    static const QRegularExpression suffix(
        QStringLiteral(R"((?:\s+-\s+Topic|\s*VEVO|\s+[\(\[]?Official(?:\s+(?:Artist\s+|YouTube\s+|Music\s+)?Channel)?[\)\]]?)$)"),
        QRegularExpression::CaseInsensitiveOption);

    const QString full = name.simplified();
    const QString cleaned = QString(full).remove(suffix).trimmed();
    const QString artist = cleaned.isEmpty() ? full : cleaned;

    const bool bTopic = full.endsWith(QStringLiteral(" - Topic"), Qt::CaseInsensitive);

    const QString key = CatalogSubsystem::MakeKey(artist);
    const CatalogEntry* entry = FindArtist(key, artist);
    Navigation::Get().openArtist(entry ? entry->key : key, entry ? entry->name : artist, bTopic ? QString() : newChannelUrl, imageUrl);
}

bool ArtistOnlineViewModel::openOfTrack(int trackId)
{
    const Track* track = LibrarySubsystem::Get().FindTrack(TrackId{static_cast<quint32>(trackId)});
    const QStringList artists = track ? CatalogSubsystem::SplitArtists(track->tags.artist) : QStringList();
    if (artists.isEmpty())
        return false;

    open(artists.first());
    return true;
}

void ArtistOnlineViewModel::openChannelOfTrack(int trackId)
{
    const Track* track = LibrarySubsystem::Get().FindTrack(TrackId{static_cast<quint32>(trackId)});
    if (track && !track->tags.album.isEmpty())
        open(track->tags.album, track->stream.channelUrl);
}

void ArtistOnlineViewModel::SetEnabled(bool bValue)
{
    if (bEnabled == bValue)
        return;

    bEnabled = bValue;
    QTomlUtils::SetPropertyValue(AppConfigs::Settings, AppConfigs::SettingsKeys::ArtistOnlineLookup, bValue);
    Load();
}

QString ArtistOnlineViewModel::GetUpdatedText() const
{
    const auto found = cache.constFind(artistKey);
    if (found == cache.cend())
        return {};

    const qint64 minutes = found->time.secsTo(QDateTime::currentDateTime()) / 60;
    if (minutes < 1)
        return QStringLiteral("just now");
    return minutes < 60 ? QStringLiteral("%1 min ago").arg(minutes) : QStringLiteral("%1 h ago").arg(minutes / 60);
}

void ArtistOnlineViewModel::Follow()
{
    const Navigation& navigation = Navigation::Get();
    if (navigation.GetPage() != Navigation::Collection || navigation.GetCollectionKind() != QStringLiteral("artist"))
        return;

    const QString key = navigation.GetCollectionKey();
    const CatalogEntry* entry = FindArtist(key, navigation.GetCollectionName());
    artistName = entry ? entry->name : navigation.GetCollectionName();
    channelUrl = navigation.GetCollectionUrl();
    if (key != artistKey)
    {
        artistKey = key;
        Load();
    }
    else
    {
        emit changed();
    }
}

void ArtistOnlineViewModel::Clear()
{
    ++generation;
    error.clear();
    songs.clear();
    appearances.clear();
    shown.clear();
    owned.clear();
}

void ArtistOnlineViewModel::Load()
{
    Clear();
    OnlinePageViewModel::DropUnusedTransientTracks();

    state = Idle;
    if (!artistName.isEmpty() && bEnabled)
    {
        if (cache.contains(artistKey))
        {
            Show();
            return;
        }

        state = Loading;
        OnlineSubsystem::Get().FetchArtistCatalog(artistName, this,
            [this, current = generation, key = artistKey, name = Normalize(artistName)](
                const OnlineArtistCatalog& catalog, const QString& failure) {
                if (current != generation)
                    return;

                if (!failure.isEmpty())
                {
                    state = Failed;
                    error = failure;
                    emit changed();
                    return;
                }

                const auto named = [&name](const QStringList& artists, const QString& title) {
                    return IsCredited(title, name)
                        || std::any_of(artists.cbegin(), artists.cend(), [&](const QString& artist) { return Normalize(artist) == name; });
                };

                Found found;
                found.time = QDateTime::currentDateTime();
                for (const OnlineSong& song : catalog.songs)
                {
                    if (named(song.artists, song.entry.title))
                        found.catalog.songs.append(song);
                }
                for (const OnlineRelease& release : catalog.releases)
                {
                    if (!release.artists.isEmpty() && Normalize(release.artists.first()) == name)
                        found.catalog.releases.append(release);
                }
                cache.insert(key, found);
                Show();
            });
    }

    Rebuild();
    emit changed();
}

void ArtistOnlineViewModel::refresh()
{
    cache.remove(artistKey);
    Load();
}

void ArtistOnlineViewModel::Show()
{
    const QString name = Normalize(artistName);
    LibrarySubsystem& library = LibrarySubsystem::Get();

    QSet<QString> seen;
    for (const OnlineSong& song : cache.value(artistKey).catalog.songs)
    {
        const bool bOwn = Normalize(song.artists.first()) == name;
        const QString titleKey = Normalize(song.entry.title);
        const QString songKey = bOwn ? titleKey : Normalize(song.artists.first()) + QLatin1Char('/') + titleKey;
        if (seen.contains(songKey))
            continue;
        seen.insert(songKey);

        TagsComponent tags;
        tags.title = song.entry.title;
        tags.artist = song.artists.join(QStringLiteral(", "));
        tags.album = song.album;
        tags.durationMs = song.entry.durationMs;

        const TrackId id = library.AddOnlineTrack(song.entry.pageUrl, tags, song.entry.thumbnailUrl, song.entry.channelUrl);
        const Track* track = library.FindTrack(id);
        if (!track || shown.contains(id))
            continue;

        if (track->IsInLibrary())
            owned.insert(id);
        shown.insert(id);
        (bOwn ? songs : appearances).append({id, titleKey});
    }

    state = Done;
    Rebuild();
    emit changed();
}

void ArtistOnlineViewModel::Rebuild()
{
    LibrarySubsystem& library = LibrarySubsystem::Get();

    QSet<QString> localTitles;
    if (const CatalogEntry* entry = FindArtist(artistKey, artistName))
    {
        for (TrackId id : entry->tracks)
        {
            const Track* track = library.FindTrack(id);
            if (track && (!shown.contains(id) || owned.contains(id)))
                localTitles.insert(Normalize(track->tags.title));
        }
    }

    const auto collect = [&](const QList<Song>& from) {
        QList<TrackData> data;
        for (const Song& song : from)
        {
            const Track* track = library.FindTrack(song.id);
            if (track && !owned.contains(song.id) && !localTitles.contains(song.titleKey))
                data.append(LibraryViewModel::ToTrackData(*track));
        }
        return data;
    };
    tracksModel.SetTracks(collect(songs));
    appearsModel.SetTracks(collect(appearances));

    RebuildAlbums();
}

void ArtistOnlineViewModel::RebuildAlbums()
{
    struct Album
    {
        QVariantMap data;
        int year = 0;
        int localCount = 0;
    };

    const LibrarySubsystem& library = LibrarySubsystem::Get();
    ArtworkSubsystem& artwork = ArtworkSubsystem::Get();
    const CatalogEntry* artist = FindArtist(artistKey, artistName);

    QHash<QString, OnlineRelease> releases;
    QStringList order;
    if (bEnabled)
    {
        for (const OnlineRelease& release : cache.value(artistKey).catalog.releases)
        {
            const QString key = Normalize(release.title);
            if (releases.contains(key))
                continue;
            releases.insert(key, release);
            order.append(key);
        }
    }

    QList<Album> rows;
    QSet<TrackId> own;
    if (artist)
        own = QSet<TrackId>(artist->tracks.cbegin(), artist->tracks.cend());

    for (const CatalogEntry& entry : CatalogSubsystem::Get().GetEntries(CatalogKind::Album))
    {
        Album album;
        for (TrackId id : entry.tracks)
        {
            const Track* track = library.FindTrack(id);
            if (own.contains(id) && track && track->HasLocalFile())
                ++album.localCount;
        }
        if (album.localCount == 0)
            continue;

        const OnlineRelease release = releases.take(Normalize(entry.name));
        album.year = entry.year > 0 ? entry.year : release.year;

        QString detail = album.year > 0 ? QStringLiteral("%1 · ").arg(album.year) : QString();
        detail += TracksText(album.localCount);

        const QUrl image = artwork.GetImageUrl(entry.kind, entry.imageName);
        if (image.isEmpty())
        {
            QMetaObject::invokeMethod(&artwork, [entry] { ArtworkSubsystem::Get().Request(entry); }, Qt::QueuedConnection);
        }
        album.data = {
            {QStringLiteral("name"), entry.name},
            {QStringLiteral("detail"), detail},
            {QStringLiteral("imageUrl"), image.isEmpty() ? QUrl(release.thumbnailUrl) : image},
            {QStringLiteral("key"), entry.key},
            {QStringLiteral("url"), release.playlistUrl},
        };
        rows.append(album);
    }

    for (const QString& key : std::as_const(order))
    {
        const auto release = releases.constFind(key);
        if (release == releases.cend())
            continue;

        Album album;
        album.year = release->year;
        QStringList detail{release->type};
        if (release->year > 0)
            detail.prepend(QString::number(release->year));
        album.data = {
            {QStringLiteral("name"), release->title},
            {QStringLiteral("detail"), detail.join(QStringLiteral(" · "))},
            {QStringLiteral("imageUrl"), QUrl(release->thumbnailUrl)},
            {QStringLiteral("key"), QString()},
            {QStringLiteral("url"), release->playlistUrl},
        };
        rows.append(album);
    }

    std::stable_sort(rows.begin(), rows.end(), [](const Album& a, const Album& b) {
        if ((a.localCount > 0) != (b.localCount > 0))
            return a.localCount > 0;
        return a.year > b.year;
    });

    QVariantList next;
    for (Album& album : rows)
    {
        const QString name = album.data.value(QStringLiteral("name")).toString();
        album.data.insert(QStringLiteral("localCount"), album.localCount);
        album.data.insert(QStringLiteral("initials"), CatalogViewModel::Initials(name));
        album.data.insert(QStringLiteral("tint"), CatalogViewModel::Tint(name));
        next.append(album.data);
    }

    if (next != albums)
    {
        albums = next;
        emit albumsChanged();
    }
}

QVariantList ArtistOnlineViewModel::missingIds() const
{
    QVariantList ids;
    for (const TrackData& track : tracksModel.GetTracks())
    {
        const int job = DownloadsViewModel::Get().stateOf(track.id);
        if (!track.bDownloaded && job != DownloadListModel::Queued && job != DownloadListModel::Downloading)
            ids.append(track.id);
    }
    return ids;
}
