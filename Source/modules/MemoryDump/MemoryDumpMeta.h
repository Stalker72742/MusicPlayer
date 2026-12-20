//
// Created by Stalker7274 on 18.12.2026.
//

#pragma once

#include "ModuleMeta.h"

/// @brief Description and settings of the memory dump plugin.
struct MemoryDumpMeta final : ModuleMeta
{
    MemoryDumpMeta()
        : ModuleMeta({.id = "memoryDump",
              .title = "Memory dump",
              .description = "Writes a report of what the app holds in memory, for hunting leaks. "
                             "Tray menu › Dump memory, or Ctrl+Shift+M"})
    {
    }

    SOUNDLINK_SETTING(double, keepReports, 50, {
        .title = "Reports to keep",
        .description = "Older ones are deleted when a new report is written",
        .minimum = 10,
        .maximum = 200,
        .step = 10});
};
