//
// Created by Stalker7274 on 03.10.2026.
//

#include "Player/PlayerSubsystem.h"

#include <QDebug>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>

#include <QTomlUtils/QTomlUtils.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "AppConfigs.h"
#include "Downloads/DownloadSubsystem.h"
#include "Library/LibrarySubsystem.h"
#include "Online/OnlineSubsystem.h"
#include "FfmpegBackend.h"
#include "Player/AudioDevices.h"
#include "StreamCapture.h"

namespace
{
    constexpr qint64 RestartThresholdMs = 3000;
    constexpr int VolumeSaveDelayMs = 500;
    /// Skipping through tracks and editing the queue settle before the next stream is looked up.
    constexpr int WarmUpDelayMs = 2000;
    /// Share of the track that must have played (not skipped) for its stream to be kept.
    constexpr double FullListenShare = 0.95;
    /// Larger position jumps are seeks, not listening.
    constexpr qint64 MaxListenStepMs = 1000;
    /// Gain changes smaller than this are not sent.
    constexpr double GainStepDb = 0.25;
    constexpr double MinGainDb = -24;
    constexpr double MaxGainDb = 12;

    double TargetLufs(const QString& target)
    {
        if (target == AppConfigs::NormalizeTarget::Quiet)
            return -19;
        if (target == AppConfigs::NormalizeTarget::Loud)
            return -11;
        return -14;
    }

    double RoundedVolume(float volume)
    {
        return std::round(static_cast<double>(volume) * 100) / 100;
    }

    QString RepeatToString(PlayerSubsystem::RepeatMode mode)
    {
        switch (mode)
        {
            case PlayerSubsystem::RepeatMode::All: return QStringLiteral("all");
            case PlayerSubsystem::RepeatMode::One: return QStringLiteral("one");
            default:                               return QStringLiteral("off");
        }
    }

    PlayerSubsystem::RepeatMode RepeatFromString(const QString& text)
    {
        if (text == QStringLiteral("all"))
            return PlayerSubsystem::RepeatMode::All;
        if (text == QStringLiteral("one"))
            return PlayerSubsystem::RepeatMode::One;
        return PlayerSubsystem::RepeatMode::Off;
    }

    /// The volume slider is perceptual, samples are multiplied by a linear gain.
    float PerceptualToLinear(float value)
    {
        constexpr double Log100 = 4.60517018599;
        return value >= 0.99f ? 1.0f : static_cast<float>(-std::log(1.0 - value) / Log100);
    }

    QString ExtensionOfStream(const QUrl& stream)
    {
        const QString mime = QUrlQuery(stream).queryItemValue(QStringLiteral("mime"), QUrl::FullyDecoded);
        if (mime.contains(QStringLiteral("webm")))
            return QStringLiteral("webm");
        return QStringLiteral("m4a");
    }
}

SOUNDLINK_DEFINE_SUBSYSTEM(PlayerSubsystem)

PlayerSubsystem::PlayerSubsystem()
    : player(new FfmpegBackend(this))
    , devices(new AudioDevices(this))
    , capture(std::make_unique<StreamCapture>())
{
    ConnectBackend();

    volume = static_cast<float>(qBound(0.0, AppConfigs::GetDouble(AppConfigs::SettingsKeys::PlayerVolume, 0.8), 1.0));
    bShuffle = AppConfigs::GetBool(AppConfigs::SettingsKeys::PlayerShuffle);
    repeatMode = RepeatFromString(AppConfigs::GetString(AppConfigs::SettingsKeys::PlayerRepeat));
    SetVolume(volume);
    ApplyOutputDevice();
    ApplyNormalizationSetting();

    volumeSaveTimer.setSingleShot(true);
    volumeSaveTimer.setInterval(VolumeSaveDelayMs);
    connect(&volumeSaveTimer, &QTimer::timeout, this, [this] {
        QTomlUtils::SetPropertyValue(AppConfigs::Settings, AppConfigs::SettingsKeys::PlayerVolume, RoundedVolume(volume));
    });

    connect(devices, &AudioDevices::changed, this, &PlayerSubsystem::ApplyOutputDevice);

    warmUpTimer.setSingleShot(true);
    warmUpTimer.setInterval(WarmUpDelayMs);
    connect(&warmUpTimer, &QTimer::timeout, this, &PlayerSubsystem::WarmUpNext);
    connect(this, &PlayerSubsystem::currentTrackChanged, this, [this] {
        warmedUpPage.clear();
        warmUpTimer.start();
    });
    connect(this, &PlayerSubsystem::playingChanged, &warmUpTimer, qOverload<>(&QTimer::start));
    connect(this, &PlayerSubsystem::repeatChanged, &warmUpTimer, qOverload<>(&QTimer::start));
}

PlayerSubsystem::~PlayerSubsystem() = default;

void PlayerSubsystem::ConnectBackend()
{
    connect(player, &AudioBackend::stateChanged, this, &PlayerSubsystem::playingChanged);
    connect(player, &AudioBackend::positionChanged, this, &PlayerSubsystem::positionChanged);
    connect(player, &AudioBackend::positionChanged, this, &PlayerSubsystem::OnPosition);
    connect(player, &AudioBackend::loudnessMeasured, this, &PlayerSubsystem::OnLoudnessMeasured);
    connect(player, &AudioBackend::finished, this, &PlayerSubsystem::OnBackendFinished);
    connect(player, &AudioBackend::loaded, this, &PlayerSubsystem::OnBackendLoaded);
    connect(player, &AudioBackend::errorOccurred, this, &PlayerSubsystem::OnPlayerError);
    connect(player, &AudioBackend::sourceDataReceived, this, &PlayerSubsystem::OnSourceData);
    connect(player, &AudioBackend::sourceSizeKnown, this, [this](qint64 size) { capture->SetSize(size); });
    connect(player, &AudioBackend::durationChanged, this, [this](qint64 durationMs) {
        if (durationMs > 0)
            LibrarySubsystem::Get().SetDuration(GetCurrentTrack(), durationMs);
        emit durationChanged(durationMs);
    });
}

void PlayerSubsystem::Deinitialize()
{
    if (volumeSaveTimer.isActive())
    {
        volumeSaveTimer.stop();
        QTomlUtils::SetPropertyValue(AppConfigs::Settings, AppConfigs::SettingsKeys::PlayerVolume, RoundedVolume(volume));
    }

    warmUpTimer.stop();

    delete player;
    player = nullptr;
    capture->Abort();
    delete devices;
    devices = nullptr;
}

void PlayerSubsystem::ApplyOutputDevice()
{
    if (player)
        player->SetOutputDevice(AppConfigs::GetString(AppConfigs::SettingsKeys::OutputDevice).toUtf8());
}

TrackId PlayerSubsystem::GetCurrentTrack() const
{
    return currentIndex >= 0 && currentIndex < queue.size() ? queue[currentIndex] : TrackId{};
}

bool PlayerSubsystem::IsPlaying() const
{
    if (bLoading)
        return bPlayWhenLoaded;

    return player && player->GetState() == AudioBackend::State::Playing;
}

qint64 PlayerSubsystem::GetPosition() const
{
    return player ? player->GetPosition() : 0;
}

qint64 PlayerSubsystem::GetDuration() const
{
    if (player && player->GetDuration() > 0)
        return player->GetDuration();

    const Track* track = LibrarySubsystem::Get().FindTrack(GetCurrentTrack());
    return track ? track->tags.durationMs : 0;
}

void PlayerSubsystem::PlayQueue(const QList<TrackId>& newQueue, int index)
{
    if (index < 0 || index >= newQueue.size())
        return;

    queue = newQueue;
    PlayIndex(index);
}

void PlayerSubsystem::CueQueue(const QList<TrackId>& newQueue, int index)
{
    if (index < 0 || index >= newQueue.size())
        return;

    queue = newQueue;
    CueIndex(index);
}

void PlayerSubsystem::SetQueue(const QList<TrackId>& newQueue, int index)
{
    if (index >= newQueue.size() || (index >= 0 ? newQueue[index] : TrackId{}) != GetCurrentTrack())
    {
        qWarning() << "[Player] Ignoring a queue without the current track";
        return;
    }

    queue = newQueue;
    currentIndex = index;
    warmUpTimer.start();
}

void PlayerSubsystem::PlayAt(int index)
{
    if (index >= 0 && index < queue.size())
        PlayIndex(index);
}

void PlayerSubsystem::CueIndex(int index)
{
    if (!player)
        return;

    currentIndex = index;
    bCued = true;
    ++loadRequest;
    pendingSeekMs = 0;
    AbortCapture();
    SetLoading(false);
    player->SetSource(QUrl());

    emit currentTrackChanged();
    emit playingChanged();
    emit positionChanged(0);
    emit durationChanged(GetDuration());
}

int PlayerSubsystem::FindPlayable(int index) const
{
    for (; index < queue.size(); ++index)
    {
        if (LibrarySubsystem::Get().FindTrack(queue[index]))
            return index;
    }
    return -1;
}

void PlayerSubsystem::PlayIndex(int index)
{
    if (!player)
        return;

    const TrackId id = queue.value(index);
    const Track* track = LibrarySubsystem::Get().FindTrack(id);
    if (!track)
    {
        qWarning() << "[Player] Track is no longer in the library";
        return;
    }

    currentIndex = index;
    bCued = false;
    bStopAfterCurrent = false;
    ++loadRequest;
    bStreamRetried = false;
    pendingSeekMs = 0;
    AbortCapture();
    ResetLoudness(track);

    const bool bLocal = track->HasLocalFile() && QFileInfo::exists(track->file.path);

    if (!bLocal && track->IsOnline())
    {
        player->SetSource(QUrl());
        bPlayWhenLoaded = true;
        SetLoading(true);
        LoadStream(track->stream.pageUrl, 0);
    }
    else if (bLocal)
    {
        SetLoading(false);
        player->SetSource(QUrl::fromLocalFile(track->file.path));
        player->Play();
    }
    else
    {
        SetLoading(false);
        player->SetSource(QUrl());
        qWarning() << "[Player] The file is gone:" << track->file.path;
        emit errorOccurred(QStringLiteral("The file is gone: ") + track->file.path);
    }

    LibrarySubsystem::Get().MarkPlayed(id);
    emit currentTrackChanged();
}

void PlayerSubsystem::LoadStream(const QString& pageUrl, qint64 startMs)
{
    const quint64 request = loadRequest;

    OnlineSubsystem::Get().ResolveStream(pageUrl, this, [this, request, startMs](const QUrl& stream, const QString& error) {
        if (request != loadRequest || !player)
            return;

        if (stream.isEmpty())
        {
            SetLoading(false);
            qWarning() << "[Player] Cannot play the online track:" << error;
            emit errorOccurred(error);
            return;
        }

        pendingSeekMs = startMs;
        if (const Track* track = LibrarySubsystem::Get().FindTrack(GetCurrentTrack()))
            StartCapture(*track, stream);
        player->SetSource(stream);
        if (bPlayWhenLoaded)
            player->Play();
        SetLoading(false);
    });
}

void PlayerSubsystem::WarmUpNext()
{
    if (!player || bLoading || !IsPlaying() || repeatMode == RepeatMode::One)
        return;

    int index = FindPlayable(currentIndex + 1);
    if (index < 0 && repeatMode == RepeatMode::All)
        index = FindPlayable(0);
    if (index < 0 || index == currentIndex)
        return;

    const Track* track = LibrarySubsystem::Get().FindTrack(queue[index]);
    if (!track->IsOnline() || (track->HasLocalFile() && QFileInfo::exists(track->file.path)))
        return;

    const QString pageUrl = track->stream.pageUrl;
    if (pageUrl == warmedUpPage)
        return;

    warmedUpPage = pageUrl;
    qDebug() << "[Player] Resolving the next track ahead:" << pageUrl;
    OnlineSubsystem::Get().ResolveStream(pageUrl, this, [](const QUrl&, const QString&) {});
}

void PlayerSubsystem::SetLoading(bool bValue)
{
    if (bLoading == bValue)
        return;

    bLoading = bValue;
    emit loadingChanged();
    emit playingChanged();
}

void PlayerSubsystem::OnPlayerError(const QString& message)
{
    const Track* track = LibrarySubsystem::Get().FindTrack(GetCurrentTrack());
    const bool bStreaming = track && track->IsOnline() && !(track->HasLocalFile() && QFileInfo::exists(track->file.path));
    if (bStreaming && !bStreamRetried)
    {
        qWarning() << "[Player]" << message << "- resolving the stream again";
        bStreamRetried = true;
        ++loadRequest;
        AbortCapture();

        const qint64 position = player->GetPosition();
        OnlineSubsystem::Get().ReportStreamFailed(track->stream.pageUrl);
        bPlayWhenLoaded = true;
        SetLoading(true);
        LoadStream(track->stream.pageUrl, position);
        return;
    }

    qWarning() << "[Player]" << message;
    emit errorOccurred(message);
}

void PlayerSubsystem::Play()
{
    if (!player || !GetCurrentTrack().IsValid())
        return;

    if (bCued)
    {
        PlayIndex(currentIndex);
        return;
    }
    if (bLoading)
    {
        bPlayWhenLoaded = true;
        emit playingChanged();
        return;
    }
    player->Play();
}

void PlayerSubsystem::Pause()
{
    if (!player)
        return;

    if (bLoading)
    {
        bPlayWhenLoaded = false;
        emit playingChanged();
        return;
    }
    player->Pause();
}

void PlayerSubsystem::TogglePlay()
{
    if (IsPlaying())
        Pause();
    else
        Play();
}

void PlayerSubsystem::Next()
{
    if (queue.isEmpty() || !player)
        return;

    int index = FindPlayable(currentIndex + 1);
    if (index < 0)
    {
        emit queueEnding();
        index = FindPlayable(currentIndex + 1);
    }
    if (index < 0 && repeatMode != RepeatMode::Off)
        index = FindPlayable(0);

    if (index >= 0)
        PlayIndex(index);
    else
        StopAtEnd();
}

void PlayerSubsystem::StopAtEnd()
{
    player->Stop();
    emit playingChanged();
    emit positionChanged(0);
}

void PlayerSubsystem::Previous()
{
    if (!player || !GetCurrentTrack().IsValid())
        return;

    if (player->GetPosition() > RestartThresholdMs || currentIndex == 0)
        player->Seek(0);
    else
        PlayIndex(currentIndex - 1);
}

void PlayerSubsystem::Seek(qint64 positionMs)
{
    if (player && !bCued)
        player->Seek(positionMs);
}

bool PlayerSubsystem::ReleaseFile(TrackId id)
{
    if (!player || !id.IsValid() || GetCurrentTrack() != id || bLoading || bCued)
        return false;

    const Track* track = LibrarySubsystem::Get().FindTrack(id);
    if (!track || !track->HasLocalFile() || !QFileInfo::exists(track->file.path))
        return false;

    releasedTrack = id;
    releasedPositionMs = player->GetPosition();
    bReleasedPlaying = IsPlaying();
    ++loadRequest;
    player->SetSource(QUrl());
    return true;
}

void PlayerSubsystem::RestoreFile()
{
    const TrackId id = std::exchange(releasedTrack, TrackId{});
    if (!player || !id.IsValid() || GetCurrentTrack() != id)
        return;

    const Track* track = LibrarySubsystem::Get().FindTrack(id);
    if (!track)
        return;

    if (track->HasLocalFile() && QFileInfo::exists(track->file.path))
    {
        pendingSeekMs = releasedPositionMs;
        player->SetSource(QUrl::fromLocalFile(track->file.path));
        if (bReleasedPlaying)
            player->Play();
    }
    else if (track->IsOnline())
    {
        bPlayWhenLoaded = bReleasedPlaying;
        SetLoading(true);
        LoadStream(track->stream.pageUrl, releasedPositionMs);
    }
    else if (bReleasedPlaying)
    {
        Next();
        return;
    }

    emit playingChanged();
}

void PlayerSubsystem::SetVolume(float value)
{
    volume = qBound(0.0f, value, 1.0f);
    ApplyVolume();
    volumeSaveTimer.start();
    emit volumeChanged();
}

void PlayerSubsystem::ApplyVolume()
{
    if (player)
        player->SetVolume(PerceptualToLinear(volume));
}

void PlayerSubsystem::SetShuffle(bool bValue)
{
    if (bShuffle == bValue)
        return;

    bShuffle = bValue;
    QTomlUtils::SetPropertyValue(AppConfigs::Settings, AppConfigs::SettingsKeys::PlayerShuffle, bShuffle);
    emit shuffleChanged();
}

void PlayerSubsystem::SetRepeatMode(RepeatMode mode)
{
    if (repeatMode == mode)
        return;

    repeatMode = mode;
    QTomlUtils::SetPropertyValue(AppConfigs::Settings, AppConfigs::SettingsKeys::PlayerRepeat, RepeatToString(repeatMode));
    emit repeatChanged();
}

void PlayerSubsystem::OnBackendFinished()
{
    FinishCapture();

    const bool bStop = std::exchange(bStopAfterCurrent, false);
    emit trackFinished();

    if (bStop)
    {
        const int next = FindPlayable(currentIndex + 1);
        if (next >= 0)
            CueIndex(next);
        else
            StopAtEnd();
        return;
    }

    if (repeatMode == RepeatMode::One)
    {
        player->Seek(0);
        player->Play();
        return;
    }
    Next();
}

void PlayerSubsystem::OnBackendLoaded()
{
    if (pendingSeekMs > 0)
    {
        player->Seek(pendingSeekMs);
        pendingSeekMs = 0;
    }
}

void PlayerSubsystem::StartCapture(const Track& track, const QUrl& stream)
{
    AbortCapture();

    const bool bWanted = AppConfigs::GetBool(AppConfigs::SettingsKeys::SaveWhileListening)
                      && player->GetCapabilities().testFlag(AudioBackend::SourceData);
    player->SetSourceDataEnabled(bWanted);
    if (!bWanted)
        return;

    captureExtension = ExtensionOfStream(stream);
    const QString path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                       + QStringLiteral("/stream-capture/%1.part").arg(track.id.value);
    if (capture->Start(path))
        captureTrack = track.id;
}

void PlayerSubsystem::OnSourceData(qint64 offset, const QByteArray& bytes)
{
    if (!captureTrack.IsValid())
        return;

    capture->Add(offset, bytes);
}

void PlayerSubsystem::OnPosition(qint64 positionMs)
{
    if (!captureTrack.IsValid())
        return;

    const qint64 step = positionMs - captureLastPositionMs;
    if (captureLastPositionMs >= 0 && step > 0 && step <= MaxListenStepMs)
        captureListenedMs += step;
    captureLastPositionMs = positionMs;
}

void PlayerSubsystem::FinishCapture()
{
    if (!captureTrack.IsValid())
        return;

    const qint64 duration = GetDuration();
    const bool bListened = duration > 0 && captureListenedMs >= static_cast<qint64>(duration * FullListenShare);
    if (!bListened || !capture->IsComplete())
    {
        qDebug() << "[Player] Not keeping the stream: listened" << captureListenedMs << "of" << duration << "ms, complete:"
                 << capture->IsComplete();
        AbortCapture();
        return;
    }

    const TrackId track = captureTrack;
    captureTrack = {};
    DownloadSubsystem::Get().AdoptFile(track, capture->Take(), captureExtension);
}

void PlayerSubsystem::AbortCapture()
{
    capture->Abort();
    captureTrack = {};
    captureListenedMs = 0;
    captureLastPositionMs = -1;
}

void PlayerSubsystem::ApplyNormalizationSetting()
{
    bNormalize = AppConfigs::GetBool(AppConfigs::SettingsKeys::NormalizeVolume);
    normalizeTargetLufs = TargetLufs(AppConfigs::GetString(AppConfigs::SettingsKeys::NormalizeTarget));
    UpdateNormalizationGain(true);
}

void PlayerSubsystem::ResetLoudness(const Track* track)
{
    bLoudnessWhole = track && track->loudness.bKnown;
    bLoudnessEstimate = false;
    loudnessLufs = bLoudnessWhole ? track->loudness.lufs : 0.0;
    loudnessPeak = bLoudnessWhole ? track->loudness.peak : 0.0;
    UpdateNormalizationGain(true);
}

void PlayerSubsystem::OnLoudnessMeasured(double lufs, double peak, bool bWhole)
{
    const TrackId id = GetCurrentTrack();
    if (!id.IsValid() || !std::isfinite(lufs))
        return;

    if (bWhole)
    {
        LibrarySubsystem::Get().SetLoudness(id, lufs, peak);
        bLoudnessWhole = true;
    }
    else if (bLoudnessWhole)
    {
        return;
    }
    else
    {
        bLoudnessEstimate = true;
    }

    loudnessLufs = lufs;
    loudnessPeak = peak;
    UpdateNormalizationGain(false);
}

void PlayerSubsystem::UpdateNormalizationGain(bool bForce)
{
    double gainDb = 0;
    if (bNormalize && (bLoudnessWhole || bLoudnessEstimate))
    {
        gainDb = normalizeTargetLufs - loudnessLufs;
        if (!bLoudnessWhole)
            gainDb = std::min(gainDb, 0.0);
        if (loudnessPeak > 0)
            gainDb = std::min(gainDb, -20.0 * std::log10(loudnessPeak));
        gainDb = std::clamp(gainDb, MinGainDb, MaxGainDb);
    }

    if (!bForce && std::abs(gainDb - normalizationGainDb) < GainStepDb)
        return;

    normalizationGainDb = gainDb;
    if (player)
        player->SetNormalizationGain(static_cast<float>(std::pow(10.0, gainDb / 20.0)));
}
