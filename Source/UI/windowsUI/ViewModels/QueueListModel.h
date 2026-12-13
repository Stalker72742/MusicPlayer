#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "Queue/TrackQueue.h"

/// @brief Tracks of a queue, or tracks offered to it. Keeps ids only, the rest is read from the library when asked for.
class QueueListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by QueueViewModel")

    Q_PROPERTY(int count READ GetCount NOTIFY countChanged)

public:
    enum Roles
    {
        TrackIdRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        DurationTextRole,
        TintRole,
        ArtUrlRole,
        OnlineRole,     ///< Streams: there is no file of it.
        TagsTextRole,   ///< "#rock #night".
        SourceNameRole,
        SourceTintRole
    };

    /// @param queue Where the tracks came from is read from it; may be null.
    explicit QueueListModel(const TrackQueue* queue = nullptr, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int GetCount() const { return static_cast<int>(rows.size()); }
    const QList<TrackId>& GetRows() const { return rows; }

    /// @brief Shows another list, changing only the rows that differ so the view keeps its place.
    void SetRows(const QList<TrackId>& newRows);
    /// @brief The tracks or their sources may have changed.
    void Refresh();

    /// @brief trackId, title and artist of a row.
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE QVariantList allIds() const;

signals:
    void countChanged();

private:
    const TrackQueue* queue;
    QList<TrackId> rows;
};

/// @brief What a queue is built from.
class QueueSourceModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by QueueViewModel")

    Q_PROPERTY(int count READ GetCount NOTIFY countChanged)

public:
    enum Roles
    {
        SourceIdRole = Qt::UserRole + 1,
        KindRole, ///< "playlist", "tags", "artist", "album", "genre", "list" or "exclude".
        NameRole,
        DetailRole,
        TintRole,
        TotalRole,  ///< Tracks the source has; for "exclude", how many it took out.
        InQueueRole ///< Tracks of it still waiting.
    };

    explicit QueueSourceModel(const TrackQueue& queue, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int GetCount() const { return static_cast<int>(sources.size()); }

    /// @brief Reads the sources and their counts again.
    void Refresh();

    /// @brief Colour marking the tracks of a source.
    static QColor TintOf(int sourceId);

signals:
    void countChanged();

private:
    const TrackQueue& queue;
    QList<QueueSource> sources;
    QHash<int, int> waiting;
};
