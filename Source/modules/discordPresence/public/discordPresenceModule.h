//
// Created by Stalker7274 on 18.12.2026.
//

#pragma once

#include <QDateTime>
#include <QLocalSocket>
#include <QTimer>

#include "AppModule.h"
#include "DiscordPresenceMeta.h"

class DiscordPresenceModule final : public AppModule
{
	Q_OBJECT
	Q_PLUGIN_METADATA(IID SOUNDLINK_PLUGIN_IID)
public:

	DiscordPresenceModule();

protected:

	DiscordPresenceMeta meta;

	QLocalSocket socket;
	QByteArray buffer;
	int pipeIndex = 0;
	bool bReady = false;
	bool bStarted = false;

	QTimer reconnectTimer;
	QTimer updateTimer;
	QTimer pauseTimer;
	/// Paused for longer than the timeout: the activity is cleared.
	bool bPauseExpired = false;
	QDateTime lastSent;

	/// What was last sent, without its timestamps (they move with the clock), and the start it had.
	QByteArray lastActivity;
	qint64 lastStartMs = 0;

public:

	void Start(AppInstance& app) override;
	void Deinitialize();
	bool eventFilter(QObject* watched, QEvent* event) override;
	void OnSettingChanged(const ModuleSetting& setting) override;

	/// @brief Whether Discord has answered the handshake.
	bool IsConnected() const { return bReady; }

protected:

	enum Opcode : quint32
	{
		Handshake = 0,
		Frame = 1,
		Close = 2,
		Ping = 3,
		Pong = 4
	};

	void Connect();
	/// Drops the connection, which clears the activity, and connects again: the app id is sent only on connecting.
	void Reconnect();
	void TryPipe(int index);
	void OnConnected();
	void OnDisconnected();
	void OnReadyRead();

	/// The id from the settings, or SoundLink's own if the field was left empty.
	QString GetAppId() const;

	void Send(Opcode opcode, const QJsonObject& payload);

	/// Builds the activity of the current track and sends it when the rate limit allows.
	void ScheduleUpdate();
	/// Starts the pause timeout while paused, stops it and shows the track again once playing.
	void UpdatePauseTimeout();
	void SendActivity();
	QJsonObject BuildActivity() const;
};
