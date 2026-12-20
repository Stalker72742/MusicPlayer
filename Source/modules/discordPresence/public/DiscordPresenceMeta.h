//
// Created by Stalker7274 on 18.12.2026.
//

#pragma once

#include "ModuleMeta.h"

/// @brief Description and settings of the Discord plugin.
struct DiscordPresenceMeta final : ModuleMeta
{
	Q_GADGET
public:
	enum class ActivityStatusType { AppName, SongTitle };
	Q_ENUM(ActivityStatusType)
	enum class ActivityDetails { SongTitle, SongTitleAndArtist };
	Q_ENUM(ActivityDetails)
	enum class DescriptionSource { Artist, PlaylistName };
	Q_ENUM(DescriptionSource)
	enum class ActionOnPause { hidePresence, showPresence, showPresenceForSeconds };
	Q_ENUM(ActionOnPause)

    DiscordPresenceMeta()
        : ModuleMeta({.id = "DiscordPresence",
              .title = "Discord presence",
              .description = "Shows what you listen to in your Discord status"})
    {
    }

	SOUNDLINK_SETTING(ActivityStatusType, activityStatusType, ActivityStatusType::SongTitle, {
		.title = "Status text",
		.description = "Shown after \"Listening to\" under your name",
		.choices = {{ActivityStatusType::AppName, "App name"}, {ActivityStatusType::SongTitle, "Track"}}
	});

	SOUNDLINK_SETTING(ActivityDetails, activityDetails, ActivityDetails::SongTitle, {
		.title = "First line",
		.description = "The bold line of the activity in your profile",
		.choices = {{ActivityDetails::SongTitle, "Title"}, {ActivityDetails::SongTitleAndArtist, "Title and artist"}}
	});

	SOUNDLINK_SETTING(DescriptionSource, activityDescription, DescriptionSource::Artist, {
		.title = "Second line",
		.description = "The line below it. Outside a playlist it is always the artist",
		.choices = {{DescriptionSource::Artist, "Artist"}, {DescriptionSource::PlaylistName, "Playlist"}}
	});

	SOUNDLINK_SETTING(bool, addPauseStateToDesc, true, {
		.title = "Show \"Paused\"",
		.description = "Add it to the second line while the music is paused"
	});

	SOUNDLINK_SETTING(ActionOnPause, actionOnPause, ActionOnPause::showPresenceForSeconds, {
		.title = "When paused",
		.description = "Whether a paused track stays in Discord",
		.choices = {{ActionOnPause::hidePresence, "Hide"}, {ActionOnPause::showPresence, "Keep"},
			{ActionOnPause::showPresenceForSeconds, "Hide later"}}
	});

	SOUNDLINK_SETTING(int, showPresenceForSeconds, 300, {
		.title = "Hide after",
		.description = "How long a paused track stays with \"Hide later\"",
		.minimum = 1,
		.maximum = 86400,
		.unit = "seconds"
	});

	SOUNDLINK_SETTING(QString, customDiscordAppId, "1556337315482173460", {
		.title = "Discord app ID",
		.description = "Your own app from the Discord Developer Portal, for another name after \"Listening to\""
	});
};