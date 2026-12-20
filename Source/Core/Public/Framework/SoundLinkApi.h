//
// Created by Stalker7274 on 18.12.2026.
//

#pragma once

#include <qglobal.h>

/// @brief Marks what the plugins can use: SoundLink.exe exports it, a plugin's DLL imports it.
///
/// Something without the mark does not link into a plugin.
#ifdef SOUNDLINK_BUILD
#define SOUNDLINK_API Q_DECL_EXPORT
#else
#define SOUNDLINK_API Q_DECL_IMPORT
#endif
