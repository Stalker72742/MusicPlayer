#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "Library/Track.h"
#include "Online/OnlineTypes.h"
#include "TrackListModel.h"

struct CatalogEntry;
class QJSEngine;
class QQmlEngine;

/// @brief What YouTube Music has of the open artist, and the artist's albums from both sides. QML singleton.
///
/// Follows Navigation (page Collection, kind artist). An artist is looked up once per session, refresh() asks again.
/// The songs are transient tracks until saved or downloaded; songs the library already has are left out.
class ArtistOnlineViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(LookupState state READ GetState NOTIFY changed)
    /// @brief YouTube channel of the open artist; empty unless it was opened from one.
    Q_PROPERTY(QString channelUrl READ GetChannelUrl NOTIFY changed)
    Q_PROPERTY(QString error READ GetError NOTIFY changed)
    /// @brief Whether artists are looked up online at all; kept in the config.
    Q_PROPERTY(bool enabled READ IsEnabled WRITE SetEnabled NOTIFY changed)
    /// @brief "just now", "5 min ago"; empty before the first lookup.
    Q_PROPERTY(QString updatedText READ GetUpdatedText NOTIFY changed)
    /// @brief Songs of the artist that the library does not have.
    Q_PROPERTY(TrackListModel* tracks READ GetTracks CONSTANT)
    /// @brief Songs of others with the artist: features and remixes.
    Q_PROPERTY(TrackListModel* appearsOn READ GetAppearsOn CONSTANT)
    /// @brief Maps with name, detail, imageUrl, initials, tint, localCount, key (catalog album, may be empty)
    ///        and url (public playlist of the release, may be empty). On disk first, then the newest.
    Q_PROPERTY(QVariantList albums READ GetAlbums NOTIFY albumsChanged)

public:
    /// @brief State of the lookup.
    enum LookupState
    {
        Idle,    ///< No artist open, or the lookup is off.
        Loading, ///< Asking YouTube Music.
        Done,    ///< The lists are filled.
        Failed   ///< See error.
    };
    Q_ENUM(LookupState)

    /// @brief The instance shared by C++ and QML.
    static ArtistOnlineViewModel& Get();
    /// @brief QML singleton factory; returns Get().
    static ArtistOnlineViewModel* create(QQmlEngine*, QJSEngine*);

    LookupState GetState() const { return state; }
    QString GetError() const { return error; }
    QString GetChannelUrl() const { return channelUrl; }
    bool IsEnabled() const { return bEnabled; }
    void SetEnabled(bool bValue);
    QString GetUpdatedText() const;
    TrackListModel* GetTracks() { return &tracksModel; }
    TrackListModel* GetAppearsOn() { return &appearsModel; }
    QVariantList GetAlbums() const { return albums; }

    /// @brief Opens the page of an artist by name, whether the library has it or not.
    /// @param name As a channel is called: "X - Topic", "XVEVO" and "X Official" open X.
    /// @param channelUrl Offered on the page, may be empty; ignored for "X - Topic", whose channel lists no videos.
    /// @param imageUrl Shown while the artist has no picture, may be empty.
    Q_INVOKABLE void open(const QString& name, const QString& channelUrl = {}, const QString& imageUrl = {});
    /// @brief Opens the page of the first artist of a track; false if it names none.
    Q_INVOKABLE bool openOfTrack(int trackId);
    /// @brief Opens the page of who uploaded a YouTube search result, whose album is the channel's name.
    Q_INVOKABLE void openChannelOfTrack(int trackId);

    /// @brief The catalog entry of an artist by key, otherwise by a name that differs only in spaces and punctuation.
    static const CatalogEntry* FindArtist(const QString& key, const QString& name);

    /// @brief Looks the open artist up again.
    Q_INVOKABLE void refresh();
    /// @brief Ids of the songs that are neither on disk nor in the download queue.
    Q_INVOKABLE QVariantList missingIds() const;

    /// @brief Transient tracks the page shows, to be kept by OnlinePageViewModel::DropUnusedTransientTracks().
    const QSet<TrackId>& GetShownTracks() const { return shown; }

signals:
    void changed();
    void albumsChanged();

private:
    ArtistOnlineViewModel();

    /// An online song on the page.
    struct Song
    {
        TrackId id;
        QString titleKey;
    };

    /// What was found for an artist, only the rows that name them.
    struct Found
    {
        OnlineArtistCatalog catalog;
        QDateTime time;
    };

    void Follow();
    void Load();
    void Show();
    void Clear();
    void Rebuild();
    void RebuildAlbums();

    /// Title or name reduced to letters and digits, without notes such as "(Official Video)".
    static QString Normalize(const QString& text);
    /// Whether a title names the artist in brackets: "Song (Artist Remix)".
    /// @param name Normalized.
    static bool IsCredited(const QString& title, const QString& name);

    LookupState state = Idle;
    QString error;
    bool bEnabled = true;

    QString artistKey;
    QString artistName;
    QString channelUrl;
    quint64 generation = 0;
    QHash<QString, Found> cache;

    QList<Song> songs;
    QList<Song> appearances;
    QSet<TrackId> shown;
    /// Songs that were in the library before the page opened.
    QSet<TrackId> owned;

    TrackListModel tracksModel;
    TrackListModel appearsModel;
    QVariantList albums;
    QTimer rebuildTimer;
};
