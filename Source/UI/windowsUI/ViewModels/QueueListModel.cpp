#include "QueueListModel.h"

#include <algorithm>

#include "Library/LibrarySubsystem.h"
#include "LibraryViewModel.h"

QueueListModel::QueueListModel(const TrackQueue* queue, QObject* parent)
    : QAbstractListModel(parent)
    , queue(queue)
{
}

int QueueListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : GetCount();
}

QVariant QueueListModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};

    const TrackId id = rows[index.row()];
    if (role == TrackIdRole)
        return static_cast<int>(id.value);

    if (role == SourceNameRole || role == SourceTintRole)
    {
        const int sourceId = queue ? queue->GetSourceOf(id) : 0;
        if (role == SourceTintRole)
            return QueueSourceModel::TintOf(sourceId);

        if (queue)
        {
            for (const QueueSource& source : queue->GetSources())
            {
                if (source.id == sourceId)
                    return source.name;
            }
        }
        return QStringLiteral("Added by hand");
    }

    const Track* track = LibrarySubsystem::Get().FindTrack(id);
    const TrackData info = track ? LibraryViewModel::ToTrackData(*track) : TrackData{};
    switch (role)
    {
        case TitleRole:        return info.title;
        case ArtistRole:       return info.artist;
        case DurationTextRole: return TrackListModel::FormatDuration(info.durationSec);
        case TintRole:         return info.artTint;
        case ArtUrlRole:       return info.artUrl;
        case OnlineRole:       return info.bOnline && !info.bDownloaded;
        case TagsTextRole:
        {
            QStringList tags;
            if (track)
            {
                for (const QString& label : track->user.labels)
                    tags.append(QLatin1Char('#') + label);
            }
            return tags.join(QLatin1Char(' '));
        }
        default: return {};
    }
}

QHash<int, QByteArray> QueueListModel::roleNames() const
{
    return {
        {TrackIdRole, "trackId"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {DurationTextRole, "durationText"},
        {TintRole, "tint"},
        {ArtUrlRole, "artUrl"},
        {OnlineRole, "online"},
        {TagsTextRole, "tagsText"},
        {SourceNameRole, "sourceName"},
        {SourceTintRole, "sourceTint"},
    };
}

void QueueListModel::SetRows(const QList<TrackId>& newRows)
{
    const qsizetype oldSize = rows.size();
    const qsizetype shorter = std::min(oldSize, newRows.size());

    qsizetype head = 0;
    while (head < shorter && rows[head] == newRows[head])
        ++head;
    qsizetype tail = 0;
    while (tail < shorter - head && rows[oldSize - 1 - tail] == newRows[newRows.size() - 1 - tail])
        ++tail;

    const qsizetype removed = oldSize - head - tail;
    const qsizetype inserted = newRows.size() - head - tail;
    if (removed == 0 && inserted == 0)
        return;

    if (removed == inserted && removed > 1)
    {
        const auto first = rows.cbegin() + head;
        const auto newFirst = newRows.cbegin() + head;
        const int top = static_cast<int>(head);
        const int bottom = static_cast<int>(head + removed) - 1;
        const bool bDown = first[0] == newFirst[removed - 1] && std::equal(first + 1, first + removed, newFirst);
        const bool bUp = first[removed - 1] == newFirst[0] && std::equal(first, first + removed - 1, newFirst + 1);
        if (bDown || bUp)
        {
            if (bDown)
                beginMoveRows({}, top, top, {}, bottom + 1);
            else
                beginMoveRows({}, bottom, bottom, {}, top);
            rows = newRows;
            endMoveRows();
            return;
        }
    }

    if (removed > 0)
    {
        beginRemoveRows({}, static_cast<int>(head), static_cast<int>(head + removed) - 1);
        rows.remove(head, removed);
        endRemoveRows();
    }
    if (inserted > 0)
    {
        beginInsertRows({}, static_cast<int>(head), static_cast<int>(head + inserted) - 1);
        rows = newRows;
        endInsertRows();
    }
    if (oldSize != rows.size())
        emit countChanged();
}

void QueueListModel::Refresh()
{
    if (!rows.isEmpty())
        emit dataChanged(index(0), index(GetCount() - 1));
}

QVariantMap QueueListModel::get(int row) const
{
    const Track* track = LibrarySubsystem::Get().FindTrack(rows.value(row));
    if (!track)
        return {};

    return {{"trackId", static_cast<int>(track->id.value)}, {"title", track->tags.title},
        {"artist", track->tags.artist}};
}

QVariantList QueueListModel::allIds() const
{
    QVariantList ids;
    ids.reserve(rows.size());
    for (TrackId id : rows)
        ids.append(static_cast<int>(id.value));
    return ids;
}

QueueSourceModel::QueueSourceModel(const TrackQueue& queue, QObject* parent)
    : QAbstractListModel(parent)
    , queue(queue)
{
}

int QueueSourceModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : GetCount();
}

QVariant QueueSourceModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};

    const QueueSource& source = sources[index.row()];
    switch (role)
    {
        case SourceIdRole: return source.id;
        case KindRole:     return source.kind;
        case NameRole:     return source.name;
        case DetailRole:   return source.detail;
        case TintRole:     return source.kind == QStringLiteral("exclude") ? QColor(0xE04545) : TintOf(source.id);
        case TotalRole:    return source.total;
        case InQueueRole:  return waiting.value(source.id);
        default:           return {};
    }
}

QHash<int, QByteArray> QueueSourceModel::roleNames() const
{
    return {
        {SourceIdRole, "sourceId"},
        {KindRole, "kind"},
        {NameRole, "name"},
        {DetailRole, "detail"},
        {TintRole, "tint"},
        {TotalRole, "total"},
        {InQueueRole, "inQueue"},
    };
}

void QueueSourceModel::Refresh()
{
    waiting.clear();
    for (TrackId id : queue.GetAll())
        ++waiting[queue.GetSourceOf(id)];

    const QList<QueueSource>& fresh = queue.GetSources();
    const bool bSameRows = std::equal(sources.cbegin(), sources.cend(), fresh.cbegin(), fresh.cend(),
        [](const QueueSource& a, const QueueSource& b) { return a.id == b.id; });
    if (bSameRows)
    {
        sources = fresh;
        if (!sources.isEmpty())
            emit dataChanged(index(0), index(GetCount() - 1));
        return;
    }

    const qsizetype oldSize = sources.size();
    beginResetModel();
    sources = fresh;
    endResetModel();
    if (oldSize != sources.size())
        emit countChanged();
}

QColor QueueSourceModel::TintOf(int sourceId)
{
    static const QList<QRgb> tints{0x6B7FD7, 0xC98A4B, 0x5FAE8C, 0xB56FB0, 0x4FA3B8, 0xA8A04E};
    return sourceId <= 0 ? QColor(0x9A9AA0) : QColor(tints[(sourceId - 1) % tints.size()]);
}
