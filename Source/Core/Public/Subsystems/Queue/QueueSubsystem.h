//
// Created by Stalker7274 on 13.12.2026.
//

#pragma once

#include "SubsystemBase.h"

#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QString>
#include <QTimer>

#include "Queue/TrackQueue.h"

/// @brief The queue that plays and the one being put together.
///
/// GetCurrent() is what comes after the playing track: every change of it goes to PlayerSubsystem, and every step of
/// the player comes back, so the screen always shows what really plays next. Lists started from a screen go through
/// Play() and become a queue with one source. Shuffle reorders the queue itself.
///
/// Both queues and the recipes are kept in `<AppLocalData>/queue.json`; after a restart the last track is ready to
/// play, from its start.
class SOUNDLINK_API QueueSubsystem : public Subsystem<QueueSubsystem>
{
    Q_OBJECT
    friend class Subsystem<QueueSubsystem>;

public:
    /// @brief Sources and mixing of a queue, without its tracks.
    struct Recipe
    {
        QString name;
        QJsonObject definition;
    };

    /// @brief Loads the stored queues; call once the library is loaded.
    void Initialize();

    /// @brief The tracks after the playing one.
    TrackQueue& GetCurrent() { return current; }
    /// @brief The queue put together while the current one plays.
    TrackQueue& GetDraft() { return draft; }

    /// @brief Where the playing track came from: a playlist, an album...; nullptr if it was added by hand.
    const QueueSource* GetPlayingSource() const;

    /// @brief Replaces the current queue with a list and plays `tracks[index]`.
    ///
    /// With shuffle on, the chosen track plays first and the others follow in random order.
    void Play(const QList<TrackId>& tracks, int index, const QueueSource& source);

    /// @brief Adds to the current queue; starts playing if nothing was.
    int Add(const QList<TrackId>& tracks, const QueueSource* source, TrackQueue::Where where);

    /// @brief The draft becomes the current queue and plays; the draft is emptied.
    void PlayDraft();

    /// @brief Plays a track of the current queue now; those before it count as played.
    void JumpTo(TrackId track);

    const QList<Recipe>& GetRecipes() const { return recipes; }
    /// @brief Saves the sources and the mixing of a queue; a recipe of the same name is replaced.
    void SaveRecipe(const QString& name, const TrackQueue& queue);
    void RemoveRecipe(int index);
    /// @brief Fills the draft from a recipe.
    void OpenRecipe(int index);

    /// @brief Tracks the queues and recipes refer to: transient ones among them must stay in the library.
    QSet<TrackId> GetReferenced() const;

signals:
    void recipesChanged();

private:
    QueueSubsystem();

    void Deinitialize() override;

    void PushToPlayer();
    void PullFromPlayer();
    void StartPlayer(const QList<TrackId>& list, int index);
    void OnCurrentTrackChanged();
    void OnQueueEnding();
    void OnTrackFinished();
    void ApplyShuffle();
    void ApplyAtEnd();
    void OnRepeatChanged();

    QString GetStorePath() const;
    void Load();
    void Save();

    TrackQueue current;
    TrackQueue draft;
    QList<Recipe> recipes;

    /// The order before shuffle was turned on.
    QList<TrackId> plainOrder;
    /// Tracks at the start of the player's queue that were never reached: the list was started below them.
    qsizetype skippedHead = 0;
    bool bSyncing = false;
    /// A new queue is starting: its first track does not count for TrackQueue::GetStopAfter().
    bool bStarting = false;
    bool bInitialized = false;
    QTimer saveTimer;
};

SOUNDLINK_DECLARE_SUBSYSTEM(QueueSubsystem)
