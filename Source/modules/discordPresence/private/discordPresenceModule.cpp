//
// Created by Stalker7274 on 18.12.2026.
//

#include "discordPresenceModule.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "Library/LibrarySubsystem.h"
#include "Player/PlayerSubsystem.h"
#include "Playlists/PlaylistSubsystem.h"
#include "Queue/QueueSubsystem.h"

namespace
{
	constexpr int PipeCount = 10;
	constexpr int ReconnectIntervalMs = 20'000;

	constexpr int MinUpdateIntervalMs = 4'000;
	constexpr int DebounceMs = 300;

	constexpr qint64 SeekThresholdMs = 2'000;

	constexpr int ActivityTypeListening = 2;
	constexpr int StatusDisplayName = 0;
	constexpr int StatusDisplayDetails = 2;

	QString PipeName(int index)
	{
		#ifdef Q_OS_WIN
		return QStringLiteral("discord-ipc-%1").arg(index);
		#else
		QString dir = qEnvironmentVariable("XDG_RUNTIME_DIR");
		if (dir.isEmpty())
			dir = qEnvironmentVariable("TMPDIR", QStringLiteral("/tmp"));
		return dir + QStringLiteral("/discord-ipc-%1").arg(index);
		#endif
	}

	QString Clamp(QString text)
	{
		text = text.simplified();
		if (text.size() < 2)
			text = text.leftJustified(2, QChar(0x2009));
		return text.left(128);
	}

	QString GetPlaylistName()
	{
		const QueueSource* source = QueueSubsystem::Get().GetPlayingSource();
		if (!source || source->kind != QStringLiteral("playlist"))
			return {};

		const Playlist* playlist = PlaylistSubsystem::Get().Find(source->key);
		return playlist ? playlist->name : source->name;
	}
}

DiscordPresenceModule::DiscordPresenceModule()
{
	reconnectTimer.setSingleShot(true);
	reconnectTimer.setInterval(ReconnectIntervalMs);
	connect(&reconnectTimer, &QTimer::timeout, this, &DiscordPresenceModule::Connect);

	updateTimer.setSingleShot(true);
	connect(&updateTimer, &QTimer::timeout, this, &DiscordPresenceModule::SendActivity);

	pauseTimer.setSingleShot(true);
	connect(&pauseTimer, &QTimer::timeout, this, [this] {
		bPauseExpired = true;
		ScheduleUpdate();
	});

	connect(&socket, &QLocalSocket::connected, this, &DiscordPresenceModule::OnConnected);
	connect(&socket, &QLocalSocket::disconnected, this, &DiscordPresenceModule::OnDisconnected);
	connect(&socket, &QLocalSocket::readyRead, this, &DiscordPresenceModule::OnReadyRead);
	connect(&socket, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError) {
		if (!bReady && socket.state() == QLocalSocket::UnconnectedState)
			TryPipe(pipeIndex + 1);
	});

	connect(qApp, &QCoreApplication::aboutToQuit, this, &DiscordPresenceModule::Deinitialize);
}

void DiscordPresenceModule::Start(AppInstance& app)
{
	if (bStarted)
		return;
	bStarted = true;

	const PlayerSubsystem& player = PlayerSubsystem::Get();
	connect(&player, &PlayerSubsystem::currentTrackChanged, this, &DiscordPresenceModule::ScheduleUpdate);
	connect(&player, &PlayerSubsystem::playingChanged, this, &DiscordPresenceModule::UpdatePauseTimeout);
	connect(&player, &PlayerSubsystem::playingChanged, this, &DiscordPresenceModule::ScheduleUpdate);
	connect(&player, &PlayerSubsystem::loadingChanged, this, &DiscordPresenceModule::UpdatePauseTimeout);
	connect(&player, &PlayerSubsystem::loadingChanged, this, &DiscordPresenceModule::ScheduleUpdate);
	connect(&player, &PlayerSubsystem::durationChanged, this, &DiscordPresenceModule::ScheduleUpdate);
	connect(&player, &PlayerSubsystem::positionChanged, this, [this](qint64 positionMs) {
		const qint64 start = QDateTime::currentMSecsSinceEpoch() - positionMs;
		if (PlayerSubsystem::Get().IsPlaying() && qAbs(start - lastStartMs) > SeekThresholdMs)
			ScheduleUpdate();
	});
	connect(&LibrarySubsystem::Get(), &LibrarySubsystem::tracksChanged, this, &DiscordPresenceModule::ScheduleUpdate);
	connect(&PlaylistSubsystem::Get(), &PlaylistSubsystem::playlistsChanged, this, &DiscordPresenceModule::ScheduleUpdate);
	connect(&QueueSubsystem::Get().GetCurrent(), &TrackQueue::settingsChanged, this, &DiscordPresenceModule::ScheduleUpdate);

	UpdatePauseTimeout();
	Connect();
}

void DiscordPresenceModule::Deinitialize()
{
	reconnectTimer.stop();
	updateTimer.stop();
	pauseTimer.stop();

	if (bReady)
	{
		lastActivity.clear();
		Send(Frame, QJsonObject{
						{"cmd", "SET_ACTIVITY"},
						{"args", QJsonObject{{"pid", QCoreApplication::applicationPid()}, {"activity", QJsonValue::Null}}},
						{"nonce", QUuid::createUuid().toString(QUuid::WithoutBraces)},
					});
		socket.waitForBytesWritten(500);
	}
	socket.disconnect(this);
	socket.abort();
}

bool DiscordPresenceModule::eventFilter(QObject* watched, QEvent* event)
{
	return AppModule::eventFilter(watched, event);
}

void DiscordPresenceModule::OnSettingChanged(const ModuleSetting& setting)
{
	AppModule::OnSettingChanged(setting);

	if (meta.customDiscordAppId.Is(setting))
	{
		Reconnect();
		return;
	}

	if (meta.actionOnPause.Is(setting) || meta.showPresenceForSeconds.Is(setting))
	{
		pauseTimer.stop();
		bPauseExpired = false;
		UpdatePauseTimeout();
	}
	ScheduleUpdate();
}

void DiscordPresenceModule::UpdatePauseTimeout()
{
    const PlayerSubsystem& player = PlayerSubsystem::Get();
    if (player.IsPlaying() || player.IsLoading())
    {
        pauseTimer.stop();
        bPauseExpired = false;
    }
    else if (!pauseTimer.isActive() && !bPauseExpired)
    {
    	switch (meta.actionOnPause.Get())
    	{
    		case DiscordPresenceMeta::ActionOnPause::hidePresence:
    			bPauseExpired = true;
    			ScheduleUpdate();
    			break;
    		case DiscordPresenceMeta::ActionOnPause::showPresence:
    			break;
    		case DiscordPresenceMeta::ActionOnPause::showPresenceForSeconds:
    			pauseTimer.start(std::chrono::seconds(meta.showPresenceForSeconds.Get()));
    			break;
    		default:
    			break;
    	}
    }
}

void DiscordPresenceModule::Connect()
{
    if (!bStarted || socket.state() != QLocalSocket::UnconnectedState)
        return;

    TryPipe(0);
}

void DiscordPresenceModule::Reconnect()
{
	if (!bStarted)
		return;

	socket.abort();
	bReady = false;
	lastActivity.clear();
	reconnectTimer.stop();
	Connect();
}

void DiscordPresenceModule::TryPipe(int index)
{
    if (index >= PipeCount)
    {
        reconnectTimer.start();
        return;
    }

    pipeIndex = index;
    socket.abort();
    socket.connectToServer(PipeName(index));
}

void DiscordPresenceModule::OnConnected()
{
    buffer.clear();
    Send(Handshake, QJsonObject{{"v", 1}, {"client_id", GetAppId()}});
}

void DiscordPresenceModule::OnDisconnected()
{
    const bool bWasReady = bReady;
    bReady = false;
    buffer.clear();
    lastActivity.clear();

    if (bWasReady)
        qDebug() << "[Discord] Disconnected";

	reconnectTimer.start();
}

void DiscordPresenceModule::OnReadyRead()
{
    buffer += socket.readAll();

    while (buffer.size() >= 8)
    {
        const auto opcode = qFromLittleEndian<quint32>(buffer.constData());
        const auto length = qFromLittleEndian<quint32>(buffer.constData() + 4);
        if (static_cast<quint32>(buffer.size()) < 8 + length)
            return;

        const QByteArray payload = buffer.mid(8, length);
        buffer.remove(0, 8 + length);
        const QJsonObject message = QJsonDocument::fromJson(payload).object();

        switch (opcode)
        {
            case Frame:
            {
                const QString event = message.value("evt").toString();
                if (event == QStringLiteral("READY"))
                {
                    bReady = true;
                    qDebug() << "[Discord] Connected as"
                             << message.value("data").toObject().value("user").toObject().value("username").toString();
                    SendActivity();
                }
                else if (event == QStringLiteral("ERROR"))
                {
                    qWarning() << "[Discord]" << message.value("data").toObject().value("message").toString();
                }
                else if (message.value("cmd").toString() == QStringLiteral("SET_ACTIVITY"))
                {
                    const QJsonObject data = message.value("data").toObject();
                    qDebug() << "[Discord] Activity:" << (data.isEmpty() ? QStringLiteral("cleared") : data.value("details").toString());
                }
                break;
            }
            case Ping:
                Send(Pong, message);
                break;
            case Close:
                qWarning() << "[Discord] Closed:" << message.value("message").toString();
                socket.disconnectFromServer();
                return;
            default:
                break;
        }
    }
}

QString DiscordPresenceModule::GetAppId() const
{
	const QString id = meta.customDiscordAppId.Get().trimmed();
	return id.isEmpty() ? meta.customDiscordAppId.GetDefault() : id;
}

void DiscordPresenceModule::Send(Opcode opcode, const QJsonObject& payload)
{
    const QByteArray json = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    QByteArray frame(8, Qt::Uninitialized);
    qToLittleEndian<quint32>(opcode, frame.data());
    qToLittleEndian<quint32>(static_cast<quint32>(json.size()), frame.data() + 4);
    socket.write(frame + json);
    socket.flush();
}

void DiscordPresenceModule::ScheduleUpdate()
{
    if (!bReady || updateTimer.isActive())
        return;

    const qint64 sinceLast = lastSent.isValid() ? lastSent.msecsTo(QDateTime::currentDateTime()) : MinUpdateIntervalMs;
    updateTimer.start(static_cast<int>(std::max<qint64>(DebounceMs, MinUpdateIntervalMs - sinceLast)));
}

/* Example json to set activity
{
  "cmd": "SET_ACTIVITY",
  "args": {
	"pid": 42108,
	"activity": {
	  "type": 2,
	  "status_display_type": 2,
	  "details": "Never Gonna Give You Up",
	  "details_url": "https://www.youtube.com/watch?v=dQw4w9WgXcQ",
	  "state": "Rick Astley",
	  "state_url": "https://www.youtube.com/channel/UCuAXFkgsw1L7xaCfnd5JJOw",
	  "timestamps": {
		"start": 1797690000000,
		"end": 1797690213000
	  },
	  "assets": {
		"large_image": "https://i.ytimg.com/vi/dQw4w9WgXcQ/hqdefault.jpg",
		"large_text": "Whenever You Need Somebody",
		"large_url": "https://www.youtube.com/watch?v=dQw4w9WgXcQ",
		"small_image": "playing",
		"small_text": "SoundLink"
	  },
	  "buttons": [
		{ "label": "Open on YouTube", "url": "https://www.youtube.com/watch?v=dQw4w9WgXcQ" },
		{ "label": "Get SoundLink", "url": "https://github.com/Stalker72742/MusicPlayer" }
	  ]
	}
  },
  "nonce": "647d814a-4cf8-4fbb-948f-898abd24f55b"
}
 */

QJsonObject DiscordPresenceModule::BuildActivity() const
{
    if (bPauseExpired)
        return {};

    PlayerSubsystem& player = PlayerSubsystem::Get();
    const Track* track = LibrarySubsystem::Get().FindTrack(player.GetCurrentTrack());
    if (!track || player.IsCued())
        return {};

    const QString artist = track->tags.artist.isEmpty() ? track->tags.album : track->tags.artist;
	const bool bShowAppName = meta.activityStatusType.Get() == DiscordPresenceMeta::ActivityStatusType::AppName;
	QString details = meta.activityDetails.Get() == DiscordPresenceMeta::ActivityDetails::SongTitle ? Clamp(track->tags.title)
		: Clamp(track->tags.title + " " + track->tags.artist);
	QString state = artist;

	switch (meta.activityDescription.Get())
	{
		case DiscordPresenceMeta::DescriptionSource::Artist:
			break;
		case DiscordPresenceMeta::DescriptionSource::PlaylistName:
			if (const QString playlist = GetPlaylistName(); !playlist.isEmpty())
				state = playlist;
			break;
		default:
			break;
	}

	if (meta.addPauseStateToDesc.Get() && !player.IsPlaying())
	{
		state += state.isEmpty() ? QStringLiteral("Paused") : QStringLiteral(" - Paused");
	}

    QJsonObject activity{
        {"type", ActivityTypeListening},
        {"status_display_type", bShowAppName ? StatusDisplayName : StatusDisplayDetails},
        {"details", details},
    };
    if (!state.isEmpty())
        activity.insert("state", Clamp(state));

    const qint64 duration = player.GetDuration();
    if (player.IsPlaying() && !player.IsLoading() && duration > 0)
    {
        const qint64 start = QDateTime::currentMSecsSinceEpoch() - player.GetPosition();
        activity.insert("timestamps", QJsonObject{{"start", start}, {"end", start + duration}});
    }

    return activity;
}

void DiscordPresenceModule::SendActivity()
{
    if (!bReady)
        return;

    const QJsonObject activity = BuildActivity();

    QJsonObject withoutTime = activity;
    withoutTime.remove("timestamps");
    const QByteArray serialized = QJsonDocument(withoutTime).toJson(QJsonDocument::Compact)
                                + (activity.contains("timestamps") ? "+time" : "");
    const qint64 start = activity.value("timestamps").toObject().value("start").toInteger();
    if (serialized == lastActivity && qAbs(start - lastStartMs) <= SeekThresholdMs)
        return;
    lastActivity = serialized;
    lastStartMs = start;

    Send(Frame, QJsonObject{
                    {"cmd", "SET_ACTIVITY"},
                    {"args", QJsonObject{{"pid", QCoreApplication::applicationPid()},
                                 {"activity", activity.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(activity)}}},
                    {"nonce", QUuid::createUuid().toString(QUuid::WithoutBraces)},
                });
    lastSent = QDateTime::currentDateTime();
}