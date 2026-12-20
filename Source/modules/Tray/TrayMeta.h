//
// Created by Stalker7274 on 18.12.2026.
//

#pragma once

#include "ModuleMeta.h"

/// @brief Description and settings of the tray plugin.
struct TrayMeta final : ModuleMeta
{
    TrayMeta()
        : ModuleMeta({.id = "tray",
              .title = "Tray icon",
              .description = "Shows and hides the window, holds the app's menu and notifications",
              .icon = "tray"})
    {
    }

    SOUNDLINK_SETTING(bool, closeToTray, true, {
        .title = "Close to tray",
        .description = "Keep playing in the tray when the window is closed; otherwise closing quits",
        .formerKey = "general.closeToTray"});

    /// Not applied when the app restarts itself, see AppInstance::mayStartHidden().
    SOUNDLINK_SETTING(bool, startMinimized, false, {
        .title = "Start minimized",
        .description = "Start in the tray without showing the window",
        .formerKey = "general.startMinimized"});
};
