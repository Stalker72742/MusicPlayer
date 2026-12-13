//
// Created by Stalker7274 on 13.12.2026.
//

#include "MusicCatalogClient.h"

#include <QJsonDocument>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>

#include <memory>

namespace
{
    const QUrl SearchUrl(QStringLiteral("https://music.youtube.com/youtubei/v1/search?prettyPrint=false"));
    const QString ClientVersion = QStringLiteral("1.20251201.01.00");
    const QString UserAgent = QStringLiteral(
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140.0.0.0 Safari/537.36");

    const QString SongsParams = QStringLiteral("EgWKAQIIAWoKEAkQBRAKEAMQBA%3D%3D");
    const QString ReleasesParams = QStringLiteral("EgWKAQIYAWoKEAkQChAFEAMQBA%3D%3D");

    constexpr int SongPages = 5;
    constexpr int ReleasePages = 3;
    constexpr int TimeoutMs = 10'000;

    struct Part
    {
        QString text;
        QString browseId;
    };

    QList<QList<Part>> Segments(const QJsonObject& row, int column)
    {
        const QJsonArray runs = row.value("flexColumns").toArray().at(column).toObject()
                                    .value("musicResponsiveListItemFlexColumnRenderer").toObject()
                                    .value("text").toObject()
                                    .value("runs").toArray();

        QList<QList<Part>> segments{{}};
        for (const QJsonValue& value : runs)
        {
            const QJsonObject run = value.toObject();
            const QString text = run.value("text").toString();
            if (text.trimmed() == QStringLiteral("•"))
            {
                segments.append(QList<Part>{});
                continue;
            }
            segments.last().append({text, run.value("navigationEndpoint").toObject()
                                              .value("browseEndpoint").toObject()
                                              .value("browseId").toString()});
        }
        return segments;
    }

    QString Joined(const QList<Part>& parts)
    {
        QString text;
        for (const Part& part : parts)
            text += part.text;
        return text.trimmed();
    }

    QStringList ArtistNames(const QList<Part>& parts)
    {
        QStringList names;
        for (const Part& part : parts)
        {
            const QString text = part.text.trimmed();
            if (!text.isEmpty() && text != QStringLiteral("&") && text != QStringLiteral(","))
                names.append(text);
        }
        return names;
    }

    QString Thumbnail(const QJsonObject& row)
    {
        QString url = row.value("thumbnail").toObject()
                          .value("musicThumbnailRenderer").toObject()
                          .value("thumbnail").toObject()
                          .value("thumbnails").toArray().last().toObject()
                          .value("url").toString();
        static const QRegularExpression size(QStringLiteral("=w\\d+-h\\d+"));
        return url.replace(size, QStringLiteral("=w544-h544"));
    }

    QString ChannelUrl(const QList<Part>& artists)
    {
        for (const Part& artist : artists)
        {
            if (artist.browseId.startsWith(QStringLiteral("UC")))
                return QStringLiteral("https://www.youtube.com/channel/") + artist.browseId;
        }
        return {};
    }
}

struct MusicCatalogClient::Request
{
    QString query;
    Callback callback;
    OnlineArtistCatalog catalog;
    QString error;
    int pending = 2;
};

void MusicCatalogClient::Shutdown()
{
    if (network)
    {
        for (QNetworkReply* reply : network->findChildren<QNetworkReply*>())
            reply->disconnect(this);
    }
    delete network;
    network = nullptr;
}

void MusicCatalogClient::Fetch(const QString& artist, Callback callback)
{
    const auto request = std::make_shared<Request>();
    request->query = artist;
    request->callback = std::move(callback);

    FetchPage(request, true, {}, SongPages);
    FetchPage(request, false, {}, ReleasePages);
}

void MusicCatalogClient::Finish(const std::shared_ptr<Request>& request)
{
    if (--request->pending == 0)
        request->callback(request->catalog, request->catalog.songs.isEmpty() ? request->error : QString());
}

void MusicCatalogClient::FetchPage(const std::shared_ptr<Request>& request, bool bSongs, const QString& continuation,
    int pagesLeft)
{
    if (!network)
        network = new QNetworkAccessManager(this);

    QJsonObject client{{"clientName", "WEB_REMIX"}, {"clientVersion", ClientVersion}, {"hl", "en"}};
    const QString region = QLocale::territoryToCode(QLocale::system().territory());
    if (!region.isEmpty())
        client.insert("gl", region);

    QJsonObject body{{"context", QJsonObject{{"client", client}}}};
    if (continuation.isEmpty())
    {
        body.insert("query", request->query);
        body.insert("params", bSongs ? SongsParams : ReleasesParams);
    }
    else
    {
        body.insert("continuation", continuation);
    }

    QNetworkRequest post(SearchUrl);
    post.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    post.setHeader(QNetworkRequest::UserAgentHeader, UserAgent);
    post.setRawHeader("Origin", "https://music.youtube.com");
    post.setTransferTimeout(TimeoutMs);
    post.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    post.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);

    QNetworkReply* reply = network->post(post, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, request, bSongs, pagesLeft] {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError)
        {
            if (bSongs)
                request->error = QStringLiteral("YouTube Music: ") + reply->errorString();
            Finish(request);
            return;
        }

        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        QList<QJsonObject> shelves;

        const QJsonArray tabs = root.value("contents").toObject()
                                    .value("tabbedSearchResultsRenderer").toObject()
                                    .value("tabs").toArray();
        const QJsonArray sections = tabs.first().toObject()
                                        .value("tabRenderer").toObject()
                                        .value("content").toObject()
                                        .value("sectionListRenderer").toObject()
                                        .value("contents").toArray();
        for (const QJsonValue& section : sections)
            shelves.append(section.toObject().value("musicShelfRenderer").toObject());
        shelves.append(root.value("continuationContents").toObject().value("musicShelfContinuation").toObject());

        if (tabs.isEmpty() && shelves.last().isEmpty() && bSongs)
            request->error = QStringLiteral("YouTube Music: unexpected search response");

        QString next;
        for (const QJsonObject& shelf : shelves)
        {
            for (const QJsonValue& item : shelf.value("contents").toArray())
            {
                const QJsonObject row = item.toObject().value("musicResponsiveListItemRenderer").toObject();
                OnlineSong song;
                OnlineRelease release;
                if (bSongs && ParseSong(row, song))
                    request->catalog.songs.append(song);
                else if (!bSongs && ParseRelease(row, release))
                    request->catalog.releases.append(release);
            }

            const QString token = shelf.value("continuations").toArray().first().toObject()
                                      .value("nextContinuationData").toObject()
                                      .value("continuation").toString();
            if (!token.isEmpty())
                next = token;
        }

        if (next.isEmpty() || pagesLeft <= 1)
            Finish(request);
        else
            FetchPage(request, bSongs, next, pagesLeft - 1);
    });
}

bool MusicCatalogClient::ParseSong(const QJsonObject& row, OnlineSong& song)
{
    const QString videoId = row.value("playlistItemData").toObject().value("videoId").toString();
    const QList<QList<Part>> details = Segments(row, 1);
    if (videoId.isEmpty() || details.size() < 2)
        return false;

    qint64 seconds = 0;
    for (const QString& part : Joined(details.last()).split(QLatin1Char(':')))
        seconds = seconds * 60 + part.toInt();

    song.artists = ArtistNames(details.first());
    if (details.size() > 2)
        song.album = Joined(details.at(1));

    song.entry.pageUrl = QStringLiteral("https://www.youtube.com/watch?v=") + videoId;
    song.entry.title = Joined(Segments(row, 0).first());
    song.entry.channel = song.artists.join(QStringLiteral(", "));
    song.entry.channelUrl = ChannelUrl(details.first());
    song.entry.thumbnailUrl = Thumbnail(row);
    song.entry.durationMs = seconds * 1000;
    return !song.entry.title.isEmpty() && !song.artists.isEmpty();
}

bool MusicCatalogClient::ParseRelease(const QJsonObject& row, OnlineRelease& release)
{
    const QString playlistId = row.value("overlay").toObject()
                                   .value("musicItemThumbnailOverlayRenderer").toObject()
                                   .value("content").toObject()
                                   .value("musicPlayButtonRenderer").toObject()
                                   .value("playNavigationEndpoint").toObject()
                                   .value("watchPlaylistEndpoint").toObject()
                                   .value("playlistId").toString();
    const QList<QList<Part>> details = Segments(row, 1);
    if (playlistId.isEmpty() || details.size() < 2)
        return false;

    release.title = Joined(Segments(row, 0).first());
    release.type = Joined(details.first());
    release.artists = ArtistNames(details.at(1));
    release.year = details.size() > 2 ? Joined(details.last()).toInt() : 0;
    release.playlistUrl = QStringLiteral("https://www.youtube.com/playlist?list=") + playlistId;
    release.thumbnailUrl = Thumbnail(row);
    return !release.title.isEmpty();
}
