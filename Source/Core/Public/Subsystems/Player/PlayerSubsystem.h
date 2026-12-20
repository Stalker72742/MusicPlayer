//
// Created by Stalker7274 on 03.10.2026.
//

#pragma once

#include "SubsystemBase.h"

#include <QList>
#include <QTimer>

#include <memory>

#include "Library/Track.h"
#include "Player/AudioBackend.h"

class AudioDevices;
class StreamCapture;

/// @brief Plays library tracks with a queue.
///
/// A local file (scanned, or the downloaded copy of an online track) plays directly; otherwise an online track
/// plays the audio stream OnlineSubsystem resolves when it starts (IsLoading() meanwhile). While a track plays,
/// the stream of the next one is resolved ahead, so it starts without that wait.
/// Volume, shuffle, repeat and the output device are kept in the Settings config.
///
/// The sound itself is an AudioBackend's job. Bytes a backend hands out go
/// to a StreamCapture when AppConfigs::SettingsKeys::SaveWhileListening is on: a stream that was read whole
/// becomes the downloaded copy of the track once it ends by itself and was listened to (not skipped) almost all through.
///
/// Volume normalization (AppConfigs::SettingsKeys::NormalizeVolume): the gain brings the track's loudness to the
/// chosen target. A track measured whole before (LoudnessComponent) gets its gain from the first sample; otherwise
/// the backend's running estimate is followed, attenuating only, and the whole measurement is stored for next time.
/// The gain never pushes the known peak above full scale.
class SOUNDLINK_API PlayerSubsystem : public Subsystem<PlayerSubsystem>
{
    Q_OBJECT
    friend class Subsystem<PlayerSubsystem>;

public:
    ~PlayerSubsystem();

    /// @brief What happens at the end of a track and of the queue.
    enum class RepeatMode
    {
        Off, ///< The queue plays once.
        All, ///< The queue starts over.
        One  ///< The current track repeats.
    };

    /// @brief Replaces the queue and starts playing `newQueue[index]`.
    ///
    /// Lists started by the user go through QueueSubsystem::Play(), which keeps track of what is queued.
    void PlayQueue(const QList<TrackId>& newQueue, int index);

    /// @brief Puts a queue in place without playing it: Play() starts `newQueue[index]`.
    void CueQueue(const QList<TrackId>& newQueue, int index);

    /// @brief Replaces the queue around the current track, which plays on.
    /// @param index Where the current track is in `newQueue`; -1 when there is no current track.
    void SetQueue(const QList<TrackId>& newQueue, int index);

    /// @brief Plays another track of the queue.
    void PlayAt(int index);

    /// @brief Once the current track ends by itself, the next one is ready but does not play.
    void SetStopAfterCurrent(bool bValue) { bStopAfterCurrent = bValue; }

    /// @brief Resumes the current track.
    void Play();
    /// @brief Pauses the current track.
    void Pause();
    /// @brief Play() or Pause(), whichever applies.
    void TogglePlay();

    /// @brief Goes to the next track.
    ///
    /// At the end of the queue emits queueEnding(), then starts over if a repeat mode is on, otherwise stops on the
    /// last track, rewound. RepeatMode::One only applies when a track ends by itself.
    void Next();

    /// @brief Restarts the track if it has played for a few seconds, otherwise goes to the previous one.
    void Previous();

    /// @brief Moves the playback position of the current track.
    void Seek(qint64 positionMs);

    /// @brief Closes the file of the current track if it is this track, so the file can be renamed or deleted.
    ///
    /// Windows does not let a file that is open be renamed or deleted. Follow with RestoreFile().
    /// @return Whether the file was open.
    bool ReleaseFile(TrackId id);
    /// @brief Opens the current track again after ReleaseFile(), where it was and playing if it was.
    ///
    /// The file may have a new path (renamed) or be gone: then an online track streams, a local one is skipped
    /// if it was playing.
    void RestoreFile();

    /// @brief Sets the volume and saves it to the config once it settles.
    /// @param volume 0..1 on a perceptual (logarithmic) scale.
    void SetVolume(float volume);

    /// @brief Applies AppConfigs::SettingsKeys::OutputDevice: that device if present, else the system default.
    void ApplyOutputDevice();
    /// @brief Applies AppConfigs::SettingsKeys::NormalizeVolume and NormalizeTarget to what is playing.
    void ApplyNormalizationSetting();
    /// @brief Volume 0..1 on a perceptual scale.
    float GetVolume() const { return volume; }

    /// @brief Enables or disables shuffle; saved to the config. The order itself is up to QueueSubsystem.
    void SetShuffle(bool bValue);
    /// @brief Sets the repeat mode; saved to the config.
    void SetRepeatMode(RepeatMode mode);
    bool IsShuffle() const { return bShuffle; }
    RepeatMode GetRepeatMode() const { return repeatMode; }

    /// @brief The tracks of the queue.
    const QList<TrackId>& GetQueue() const { return queue; }

    /// @brief Place of the current track in GetQueue(); -1 without one.
    int GetCurrentIndex() const { return currentIndex; }

    /// @brief The current track of the queue, or an invalid id.
    TrackId GetCurrentTrack() const;

    /// @brief Whether the track is playing; while loading, whether it will play once loaded.
    bool IsPlaying() const;
    /// @brief Whether the stream of an online track is being resolved.
    bool IsLoading() const { return bLoading; }
    /// @brief The current track is only next in line: nothing is loaded until Play().
    bool IsCued() const { return bCued; }
    /// @brief Playback position in ms.
    qint64 GetPosition() const;
    /// @brief Duration of the current track in ms.
    qint64 GetDuration() const;

signals:
    void currentTrackChanged();
    void playingChanged();
    void loadingChanged();
    void positionChanged(qint64 positionMs);
    void durationChanged(qint64 durationMs);
    void volumeChanged();
    void shuffleChanged();
    void repeatChanged();
    /// @brief The current track ended by itself; emitted before anything else plays.
    void trackFinished();
    /// @brief There is nothing after the current track; a slot may still extend the queue with SetQueue().
    void queueEnding();
    /// @brief Playback failed; message is for the user.
    void errorOccurred(const QString& message);

private:
    PlayerSubsystem();

    void Deinitialize() override;

    void PlayIndex(int index);
    /// Makes a track current without loading it.
    void CueIndex(int index);
    /// The first track from `index` on that is still in the library, or -1.
    int FindPlayable(int index) const;

    /// The end of the queue without repeat.
    void StopAtEnd();
    void OnBackendFinished();
    void OnBackendLoaded();
    void OnPlayerError(const QString& message);

    void ConnectBackend();
    void ApplyVolume();

    /// Starts collecting the source being set, if the setting is on and the backend can hand out bytes.
    void StartCapture(const Track& track, const QUrl& stream);
    void OnSourceData(qint64 offset, const QByteArray& bytes);
    /// Counts the time actually listened to, for the capture.
    void OnPosition(qint64 positionMs);
    /// The track ended by itself: a complete capture listened through becomes the track's file, any other is dropped.
    void FinishCapture();
    void AbortCapture();

    /// Starts the normalization of the current track from what the library knows.
    void ResetLoudness(const Track* track);
    void OnLoudnessMeasured(double lufs, double peak, bool bWhole);
    /// Sends the gain for the current loudness to the backend.
    void UpdateNormalizationGain(bool bForce);

    /// Resolves the stream of the current online track and starts it at startMs.
    void LoadStream(const QString& pageUrl, qint64 startMs);
    /// Has the stream of the next track resolved ahead if it would stream; LoadStream() then finds it ready or on its way.
    void WarmUpNext();
    void SetLoading(bool bValue);

    AudioBackend* player = nullptr;
    AudioDevices* devices = nullptr;
    std::unique_ptr<StreamCapture> capture;
    TrackId captureTrack;
    QString captureExtension;
    qint64 captureListenedMs = 0;
    qint64 captureLastPositionMs = -1;

    /// Loudness of the current track: whole (stored or a tag) or an estimate so far.
    bool bLoudnessWhole = false;
    bool bLoudnessEstimate = false;
    double loudnessLufs = 0;
    double loudnessPeak = 0;
    double normalizationGainDb = 0;
    bool bNormalize = true;
    double normalizeTargetLufs = -14;

    /// Dragging the volume slider writes the config once it settles.
    QTimer volumeSaveTimer;

    QTimer warmUpTimer;
    /// Asked for while the current track plays: a page that failed is not tried again on every pause.
    QString warmedUpPage;

    QList<TrackId> queue;
    int currentIndex = -1;
    /// The current track is not loaded: Play() loads it.
    bool bCued = false;
    bool bStopAfterCurrent = false;

    /// Bumped on every track change: a stream resolved for an older one is dropped.
    quint64 loadRequest = 0;
    bool bLoading = false;
    bool bPlayWhenLoaded = true;
    bool bStreamRetried = false;
    qint64 pendingSeekMs = 0;

    /// Set by ReleaseFile().
    TrackId releasedTrack;
    qint64 releasedPositionMs = 0;
    bool bReleasedPlaying = false;

    float volume = 0.8f;
    bool bShuffle = false;
    RepeatMode repeatMode = RepeatMode::Off;
};

SOUNDLINK_DECLARE_SUBSYSTEM(PlayerSubsystem)
