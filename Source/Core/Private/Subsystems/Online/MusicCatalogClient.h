//
// Created by Stalker7274 on 13.12.2026.
//

#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>

#include <functional>

#include "Online/OnlineTypes.h"

class QNetworkAccessManager;

/// @brief Songs and releases of an artist from the search of YouTube Music (InnerTube, client WEB_REMIX).
///
/// Unlike the search of YouTube it gives clean titles, the artists, the album and the year. Plain HTTP, no process,
/// no cookies, no account. A page has 20 rows; several pages are read in turn. The format is undocumented.
class MusicCatalogClient : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    using Callback = std::function<void(const OnlineArtistCatalog& catalog, const QString& error)>;

    /// @brief Finds songs and releases by an artist's name; the rows may belong to other artists too.
    /// @param callback Called once; the error is empty unless no songs could be read.
    void Fetch(const QString& artist, Callback callback);
    /// @brief Drops the running requests; their callbacks are not called.
    void Shutdown();

private:
    struct Request;

    void FetchPage(const std::shared_ptr<Request>& request, bool bSongs, const QString& continuation, int pagesLeft);
    static void Finish(const std::shared_ptr<Request>& request);

    static bool ParseSong(const QJsonObject& row, OnlineSong& song);
    static bool ParseRelease(const QJsonObject& row, OnlineRelease& release);

    QNetworkAccessManager* network = nullptr;
};
