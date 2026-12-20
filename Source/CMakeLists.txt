cmake_minimum_required(VERSION 3.22)

project(SoundLink VERSION 0.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MINGW)
    set(CMAKE_RC_COMPILE_OBJECT
        "<CMAKE_RC_COMPILER> <FLAGS> -O coff <DEFINES> -i <SOURCE> -o <OBJECT>"
    )
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Concurrent Gui Widgets Network Qml Quick QuickControls2 WebSockets)
# Sync between devices: QtProtobuf messages (module qtgrpc) over HTTP/2 from the private QHttp2Connection (6.7+).
# The generated code is checked in, so only the library is needed: protoc (Qt's ProtobufTools) may be missing.
set(QT_ALLOW_MISSING_TOOLS_PACKAGES TRUE)
find_package(Qt6 6.8 REQUIRED COMPONENTS Protobuf)
unset(QT_ALLOW_MISSING_TOOLS_PACKAGES)

qt_standard_project_setup(REQUIRES 6.5)

# QTomlUtils (git submodule)
set(QTOMLUTILS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/QTomlUtils" CACHE PATH "Path to QTomlUtils sources")
if(NOT EXISTS "${QTOMLUTILS_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "QTomlUtils not found in ${QTOMLUTILS_DIR}. Run: git submodule update --init")
endif()
set(QTOMLUTILS_SHARED OFF)
add_subdirectory(${QTOMLUTILS_DIR} "${CMAKE_BINARY_DIR}/QTomlUtils")

qt_add_executable(SoundLink
        main.cpp

        # Win resources

        ui/windowsUI/Resources/ApplicationIcon/app.rc

        # Framework
        core/public/framework/SoundLinkApi.h
        core/public/framework/AppInstance.h
        core/private/framework/AppInstance.cpp
        core/public/framework/SubsystemBase.h
        core/private/framework/SubsystemBase.cpp
        core/public/framework/AppConfigs.h
        core/private/framework/AppConfigs.cpp
        core/public/framework/SystemMediaControls.h
        core/private/framework/SystemMediaControls.cpp
        core/private/framework/SmtcInterfaces.h
        core/public/framework/ModuleMeta.h
        core/private/framework/ModuleMeta.cpp
        core/public/framework/AppModule.h
        core/private/framework/AppModule.cpp

        # Library
        core/public/subsystems/Library/Track.h
        core/public/subsystems/Library/LibrarySubsystem.h
        core/private/subsystems/Library/LibrarySubsystem.cpp
        core/private/subsystems/Library/MetadataReader.h
        core/private/subsystems/Library/MetadataReader.cpp
        core/private/subsystems/Library/FileScanner.h
        core/private/subsystems/Library/FileScanner.cpp
        core/private/subsystems/Library/FolderWatcher.h
        core/private/subsystems/Library/FolderWatcher.cpp
        core/private/subsystems/Library/LibraryStorage.h
        core/private/subsystems/Library/LibraryStorage.cpp

        # Downloads
        core/public/subsystems/Downloads/DownloadSubsystem.h
        core/private/subsystems/Downloads/DownloadSubsystem.cpp

        # Playlists
        core/public/subsystems/Playlists/PlaylistSubsystem.h
        core/private/subsystems/Playlists/PlaylistSubsystem.cpp
        core/public/subsystems/Catalog/CatalogSubsystem.h
        core/private/subsystems/Catalog/CatalogSubsystem.cpp
        core/public/subsystems/Catalog/ArtworkSubsystem.h
        core/private/subsystems/Catalog/ArtworkSubsystem.cpp

        # Queue
        core/public/subsystems/Queue/TrackQueue.h
        core/private/subsystems/Queue/TrackQueue.cpp
        core/public/subsystems/Queue/QueueSubsystem.h
        core/private/subsystems/Queue/QueueSubsystem.cpp

        # Player
        core/public/subsystems/Player/PlayerSubsystem.h
        core/private/subsystems/Player/PlayerSubsystem.cpp
        core/public/subsystems/Player/AudioBackend.h
        core/public/subsystems/Player/AudioDevices.h
        core/private/subsystems/Player/AudioDevices.cpp
        core/private/subsystems/Player/FfmpegBackend.h
        core/private/subsystems/Player/FfmpegBackend.cpp
        core/private/subsystems/Player/PcmRing.h
        core/private/subsystems/Player/WasapiOutput.h
        core/private/subsystems/Player/WasapiOutput.cpp
        core/private/subsystems/Player/StreamCapture.h
        core/private/subsystems/Player/StreamCapture.cpp
        core/private/subsystems/Player/LoudnessMeter.h
        core/private/subsystems/Player/LoudnessMeter.cpp

        # Online (yt-dlp search and streams)
        core/public/subsystems/Online/OnlineTypes.h
        core/public/subsystems/Online/OnlineLink.h
        core/private/subsystems/Online/OnlineLink.cpp
        core/public/subsystems/Online/OnlineSubsystem.h
        core/private/subsystems/Online/OnlineSubsystem.cpp
        core/private/subsystems/Online/OnlineBackend.h
        core/private/subsystems/Online/OnlineBackend.cpp
        core/private/subsystems/Online/YtDlpBackend.h
        core/private/subsystems/Online/YtDlpBackend.cpp
        core/private/subsystems/Online/InnerTubeBackend.h
        core/private/subsystems/Online/InnerTubeBackend.cpp
        core/private/subsystems/Online/MusicCatalogClient.h
        core/private/subsystems/Online/MusicCatalogClient.cpp
        core/private/subsystems/Online/BrowserAssistedBackend.h
        core/private/subsystems/Online/BrowserAssistedBackend.cpp
        core/public/subsystems/Online/BrowserBridge.h
        core/private/subsystems/Online/BrowserBridge.cpp

        # yt-dlp
        core/public/subsystems/YtDlp/YtDlpSubsystem.h
        core/private/subsystems/YtDlp/YtDlpSubsystem.cpp
        core/public/subsystems/YtDlp/DenoSubsystem.h
        core/private/subsystems/YtDlp/DenoSubsystem.cpp
        core/private/subsystems/YtDlp/ReleaseAssetDownload.h
        core/private/subsystems/YtDlp/ReleaseAssetDownload.cpp

        # Sync between devices
        core/public/subsystems/Sync/SyncSubsystem.h
        core/private/subsystems/Sync/SyncSubsystem.cpp
        core/private/subsystems/Sync/SyncData.h
        core/private/subsystems/Sync/SyncData.cpp
        core/private/subsystems/Sync/SyncEngine.h
        core/private/subsystems/Sync/SyncEngine.cpp
        core/private/subsystems/Sync/SyncEngineFiles.cpp
        core/private/subsystems/Sync/SyncEngineLibrary.cpp
        core/private/subsystems/Sync/SyncEngineTransfers.cpp
        core/private/subsystems/Sync/SyncSession.h
        core/private/subsystems/Sync/SyncSession.cpp
        core/private/subsystems/Sync/SyncCrypto.h
        core/private/subsystems/Sync/SyncCrypto.cpp
        core/private/subsystems/Sync/SyncNetwork.h
        core/private/subsystems/Sync/SyncNetwork.cpp
        core/private/subsystems/Sync/GrpcTransport.h
        core/private/subsystems/Sync/GrpcTransport.cpp
        core/private/subsystems/Sync/proto/generated/sync.qpb.h
        core/private/subsystems/Sync/proto/generated/sync.qpb.cpp
        core/private/subsystems/Sync/proto/generated/sync_qtprotoreg.cpp
)

# No console window outside Debug builds; Debug keeps it for qDebug output.
set_target_properties(SoundLink PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)

target_compile_definitions(SoundLink PRIVATE SOUNDLINK_VERSION="${PROJECT_VERSION}" SOUNDLINK_BUILD)

# The plugins link to the exe: they use its classes marked with SOUNDLINK_API (see SoundLinkApi.h).
set_target_properties(SoundLink PROPERTIES ENABLE_EXPORTS ON)
target_compile_definitions(SoundLink PUBLIC
        SOUNDLINK_API_VERSION="${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")

target_include_directories(SoundLink
        PUBLIC
        core/public/framework
        core/public/subsystems
        ui/windowsUI/ViewModels
        PRIVATE
        core/private/subsystems/Sync/proto/generated
)

target_link_libraries(SoundLink PRIVATE
        Qt6::Core
        Qt6::Concurrent
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        Qt6::NetworkPrivate
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::WebSockets
        Qt6::Protobuf
        QTomlUtils::QTomlUtils
)

if(WIN32)
    target_link_libraries(SoundLink PRIVATE winmm ole32 user32 advapi32 runtimeobject uuid bcrypt)
endif()

# The sync protocol: the QtProtobuf code generated from sync.proto is checked in. sync.proto must stay identical to
# SoundLink_Kotlin/app/src/main/proto/sync.proto; after changing both, build SoundLink_regenerate_proto
# (needs protoc on PATH or -DPROTOC_EXECUTABLE=<path>).
set(SYNC_PROTO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/core/private/subsystems/Sync/proto")
if(MINGW)
    # The generated messages exceed the 32k sections of a plain COFF object in unoptimized builds.
    set_source_files_properties(${SYNC_PROTO_DIR}/generated/sync.qpb.cpp PROPERTIES COMPILE_OPTIONS "-Wa,-mbig-obj")
endif()
find_program(PROTOC_EXECUTABLE protoc)
find_program(QTPROTOBUFGEN_EXECUTABLE qtprotobufgen HINTS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}" NO_DEFAULT_PATH)
if(PROTOC_EXECUTABLE AND QTPROTOBUFGEN_EXECUTABLE)
    add_custom_target(SoundLink_regenerate_proto
            COMMAND "${PROTOC_EXECUTABLE}" "--plugin=protoc-gen-qtprotobuf=${QTPROTOBUFGEN_EXECUTABLE}"
                    "--qtprotobuf_out=${SYNC_PROTO_DIR}/generated" "-I${SYNC_PROTO_DIR}" "${SYNC_PROTO_DIR}/sync.proto"
            WORKING_DIRECTORY "${SYNC_PROTO_DIR}"
            COMMENT "Generating the sync protocol code from sync.proto"
            VERBATIM)
endif()

# Plugins (see AppModule): each is a folder <build>/Mods/<name>, where the app looks for them, with two DLLs:
# <name>.Meta.dll describes the plugin and may depend on nothing but the app and Qt Core, <name>.dll is the plugin.
#
#   soundlink_add_plugin(<name> META <header> SOURCES <file>...)
#
# The META header holds a class derived from ModuleMeta, named like the file; the code that exports it is generated.
# The app does not know the plugins, and they link to its exe, so they are built after it: build the target "all",
# not just SoundLink.
set(SOUNDLINK_PLUGINS)
set(SOUNDLINK_PLUGIN_TARGETS)
function(soundlink_add_plugin name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "META" "SOURCES")
    if(NOT arg_META OR NOT arg_SOURCES OR arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "soundlink_add_plugin(<name> META <header> SOURCES <file>...)")
    endif()
    if(NOT name MATCHES "^[A-Za-z0-9]+$")
        message(FATAL_ERROR "soundlink_add_plugin: the name must be letters and digits, got \"${name}\"")
    endif()

    get_filename_component(meta_class "${arg_META}" NAME_WE)
    get_filename_component(meta_header "${arg_META}" ABSOLUTE)
    set(meta_source "${CMAKE_CURRENT_BINARY_DIR}/plugin_meta/${meta_class}Plugin.cpp")
    configure_file(core/private/framework/ModuleMetaPlugin.cpp.in "${meta_source}" @ONLY)

    qt_add_plugin(${name}Meta MODULE)
    target_sources(${name}Meta PRIVATE ${arg_META} "${meta_source}")
    target_link_libraries(${name}Meta PRIVATE SoundLink Qt6::Core)
    set_target_properties(${name}Meta PROPERTIES OUTPUT_NAME "${name}.Meta")

    qt_add_plugin(${name} MODULE)
    target_sources(${name} PRIVATE ${arg_META} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE
            SoundLink
            Qt6::Core
            Qt6::Gui
            Qt6::Widgets
            Qt6::Network
            Qt6::Qml
            Qt6::Quick
    )

    set_target_properties(${name} ${name}Meta PROPERTIES
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Mods/${name}")
    set(SOUNDLINK_PLUGINS ${SOUNDLINK_PLUGINS} ${name} PARENT_SCOPE)
    set(SOUNDLINK_PLUGIN_TARGETS ${SOUNDLINK_PLUGIN_TARGETS} ${name} ${name}Meta PARENT_SCOPE)
endfunction()

# Which plugins are built and go into the release. Developer tools are on by default everywhere but release builds
# (Release, RelWithDebInfo, MinSizeRel), the rest everywhere; -D<option>=ON/OFF overrides it.
if(NOT CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
    set(SOUNDLINK_DEV_MODULES_DEFAULT ON)
else()
    set(SOUNDLINK_DEV_MODULES_DEFAULT OFF)
endif()

option(SOUNDLINK_MODULE_TRAY "Tray icon: closing to it, starting in it, notifications" ON)
if(SOUNDLINK_MODULE_TRAY)
    soundlink_add_plugin(Tray
            META modules/Tray/TrayMeta.h
            SOURCES
            modules/Tray/TrayIcon.h
            modules/Tray/TrayIcon.cpp
            modules/Tray/TrayModule.cpp
    )
    qt_add_resources(Tray "tray_icons"
            PREFIX "/tray"
            BASE ui/windowsUI/Resources/ApplicationIcon
            FILES
            ui/windowsUI/Resources/ApplicationIcon/tray_16.png
            ui/windowsUI/Resources/ApplicationIcon/tray_20.png
            ui/windowsUI/Resources/ApplicationIcon/tray_24.png
            ui/windowsUI/Resources/ApplicationIcon/tray_32.png
            ui/windowsUI/Resources/ApplicationIcon/tray_40.png
            ui/windowsUI/Resources/ApplicationIcon/tray_48.png
    )
endif()

option(SOUNDLINK_MODULE_DISCORD_PRESENCE "Discord Rich Presence" ON)
if(SOUNDLINK_MODULE_DISCORD_PRESENCE)
    soundlink_add_plugin(DiscordPresence
            META modules/discordPresence/public/DiscordPresenceMeta.h
            SOURCES
            modules/discordPresence/public/discordPresenceModule.h
            modules/discordPresence/private/discordPresenceModule.cpp
    )
    target_include_directories(DiscordPresence PRIVATE modules/discordPresence/public)
endif()

option(SOUNDLINK_MODULE_MEMORY_DUMP "Memory report for hunting leaks: menu command and Ctrl+Shift+M" ${SOUNDLINK_DEV_MODULES_DEFAULT})
if(SOUNDLINK_MODULE_MEMORY_DUMP)
    soundlink_add_plugin(MemoryDump
            META modules/MemoryDump/MemoryDumpMeta.h
            SOURCES
            modules/MemoryDump/MemoryDump.h
            modules/MemoryDump/MemoryDump.cpp
            modules/MemoryDump/MemoryDumpModule.cpp
    )
    target_link_libraries(MemoryDump PRIVATE Qt6::QmlPrivate)
    if(WIN32)
        target_link_libraries(MemoryDump PRIVATE psapi)
    endif()
endif()
message(STATUS "SoundLink plugins: ${SOUNDLINK_PLUGINS}")

# FFmpeg: built from source by tools/build-ffmpeg.sh (LGPL, audio only), used for playback, tags and by yt-dlp.
set(FFMPEG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/ffmpeg")
if(NOT EXISTS "${FFMPEG_DIR}/include/libavcodec/avcodec.h")
    message(FATAL_ERROR "FFmpeg not found in ${FFMPEG_DIR}. Run in Git Bash, with MinGW on PATH: tools/build-ffmpeg.sh")
endif()
target_include_directories(SoundLink PRIVATE "${FFMPEG_DIR}/include")
target_link_directories(SoundLink PRIVATE "${FFMPEG_DIR}/lib")
target_link_libraries(SoundLink PRIVATE avformat avcodec avutil swresample)
file(GLOB FFMPEG_RUNTIME "${FFMPEG_DIR}/bin/*.dll" "${FFMPEG_DIR}/bin/ffmpeg.exe" "${FFMPEG_DIR}/bin/FFmpeg-LICENSE.txt")

# QML module "SoundLink": every file is a type of the module, Theme is its singleton
set(QML_DIR ui/windowsUI/Widgets)

qt_policy(SET QTP0004 NEW)

set_source_files_properties(${QML_DIR}/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(SoundLink
        URI SoundLink
        VERSION 1.0
        QML_FILES
        ${QML_DIR}/WindowsMainWindow.qml
        ${QML_DIR}/Theme.qml
        ${QML_DIR}/Screens/HomeScreen.qml
        ${QML_DIR}/Screens/SearchScreen.qml
        ${QML_DIR}/Screens/OnlinePageScreen.qml
        ${QML_DIR}/Screens/PlaylistsScreen.qml
        ${QML_DIR}/Screens/PlaylistScreen.qml
        ${QML_DIR}/Screens/DownloadsScreen.qml
        ${QML_DIR}/Screens/SettingsScreen.qml
        ${QML_DIR}/Screens/AboutScreen.qml
        ${QML_DIR}/Screens/UpdatesScreen.qml
        ${QML_DIR}/Screens/CollectionScreen.qml
        ${QML_DIR}/Screens/ArtistScreen.qml
        ${QML_DIR}/Screens/QueueScreen.qml
        ${QML_DIR}/Sections/ArtistOverview.qml
        ${QML_DIR}/Sections/QueueBuilderPanel.qml
        ${QML_DIR}/Sections/PluginsPanel.qml
        ${QML_DIR}/Components/Chip.qml
        ${QML_DIR}/Components/CheckMark.qml
        ${QML_DIR}/Components/QueueRow.qml
        ${QML_DIR}/Components/OnlineTrackRow.qml
        ${QML_DIR}/Components/AlbumCard.qml
        ${QML_DIR}/Dialogs/AddToQueueDialog.qml
        ${QML_DIR}/Sections/AppTitleBar.qml
        ${QML_DIR}/Sections/LinkDropOverlay.qml
        ${QML_DIR}/Sections/LibraryView.qml
        ${QML_DIR}/Sections/PlayerBar.qml
        ${QML_DIR}/Sections/ResizeHandle.qml
        ${QML_DIR}/Sections/WindowResizeFrame.qml
        ${QML_DIR}/Sections/SideBar.qml
        ${QML_DIR}/Sections/SearchSuggestions.qml
        ${QML_DIR}/Sections/TrackShelf.qml
        ${QML_DIR}/Sections/CatalogGrid.qml
        ${QML_DIR}/Components/AlbumArt.qml
        ${QML_DIR}/Components/OnlineCollectionList.qml
        ${QML_DIR}/Components/CatalogArt.qml
        ${QML_DIR}/Components/AppIcon.qml
        ${QML_DIR}/Components/IconButton.qml
        ${QML_DIR}/Components/NavItem.qml
        ${QML_DIR}/Components/NavSection.qml
        ${QML_DIR}/Components/PlaybackButton.qml
        ${QML_DIR}/Components/PlayButton.qml
        ${QML_DIR}/Components/ProgressSlider.qml
        ${QML_DIR}/Components/SearchField.qml
        ${QML_DIR}/Components/TabPill.qml
        ${QML_DIR}/Components/TitleBarButton.qml
        ${QML_DIR}/Components/TrackRow.qml
        ${QML_DIR}/Components/TrackCard.qml
        ${QML_DIR}/Components/TrackMenu.qml
        ${QML_DIR}/Components/AppScrollBar.qml
        ${QML_DIR}/Components/MenuEntry.qml
        ${QML_DIR}/Components/MenuDivider.qml
        ${QML_DIR}/Components/ContextMenu.qml
        ${QML_DIR}/Components/PlaylistMenu.qml
        ${QML_DIR}/Components/CatalogMenu.qml
        ${QML_DIR}/Dialogs/TrackPropertiesWindow.qml
        ${QML_DIR}/Components/InputField.qml
        ${QML_DIR}/Components/Dropdown.qml
        ${QML_DIR}/Dialogs/ModalDialog.qml
        ${QML_DIR}/Dialogs/TextPromptDialog.qml
        ${QML_DIR}/Dialogs/ConfirmDialog.qml
        ${QML_DIR}/Dialogs/SmartPlaylistDialog.qml
        ${QML_DIR}/Components/ScreenHeader.qml
        ${QML_DIR}/Components/EmptyState.qml
        ${QML_DIR}/Components/TextButton.qml
        ${QML_DIR}/Components/ToggleSwitch.qml
        ${QML_DIR}/Components/SettingRow.qml
        ${QML_DIR}/Components/SyncPanel.qml
        ${QML_DIR}/Components/RestartBar.qml
        ${QML_DIR}/Components/SyncSettingControl.qml
        SOURCES
        ui/windowsUI/ViewModels/IconImageProvider.h
        ui/windowsUI/ViewModels/IconImageProvider.cpp
        ui/windowsUI/ViewModels/Navigation.h
        ui/windowsUI/ViewModels/Navigation.cpp
        ui/windowsUI/ViewModels/SettingsCategories.h
        ui/windowsUI/ViewModels/SettingsModel.h
        ui/windowsUI/ViewModels/SettingsModel.cpp
        ui/windowsUI/ViewModels/PluginsViewModel.h
        ui/windowsUI/ViewModels/PluginsViewModel.cpp
        ui/windowsUI/ViewModels/TrackListModel.h
        ui/windowsUI/ViewModels/TrackListModel.cpp
        ui/windowsUI/ViewModels/PlaylistListModel.h
        ui/windowsUI/ViewModels/PlaylistListModel.cpp
        ui/windowsUI/ViewModels/LibraryViewModel.h
        ui/windowsUI/ViewModels/LibraryViewModel.cpp
        ui/windowsUI/ViewModels/PlayerViewModel.h
        ui/windowsUI/ViewModels/PlayerViewModel.cpp
        ui/windowsUI/ViewModels/AppInfoViewModel.h
        ui/windowsUI/ViewModels/AppInfoViewModel.cpp
        ui/windowsUI/ViewModels/LocalBuildPicker.h
        ui/windowsUI/ViewModels/LocalBuildPicker.cpp
        ui/windowsUI/ViewModels/CatalogViewModel.h
        ui/windowsUI/ViewModels/CatalogViewModel.cpp
        ui/windowsUI/ViewModels/SuggestionListModel.h
        ui/windowsUI/ViewModels/SuggestionListModel.cpp
        ui/windowsUI/ViewModels/SearchViewModel.h
        ui/windowsUI/ViewModels/SearchViewModel.cpp
        ui/windowsUI/ViewModels/OnlinePageViewModel.h
        ui/windowsUI/ViewModels/OnlinePageViewModel.cpp
        ui/windowsUI/ViewModels/OnlineViewModel.h
        ui/windowsUI/ViewModels/OnlineViewModel.cpp
        ui/windowsUI/ViewModels/PlaylistsViewModel.h
        ui/windowsUI/ViewModels/PlaylistsViewModel.cpp
        ui/windowsUI/ViewModels/ArtistOnlineViewModel.h
        ui/windowsUI/ViewModels/ArtistOnlineViewModel.cpp
        ui/windowsUI/ViewModels/QueueListModel.h
        ui/windowsUI/ViewModels/QueueListModel.cpp
        ui/windowsUI/ViewModels/QueueViewModel.h
        ui/windowsUI/ViewModels/QueueViewModel.cpp
        ui/windowsUI/ViewModels/DownloadsViewModel.h
        ui/windowsUI/ViewModels/DownloadsViewModel.cpp
        ui/windowsUI/ViewModels/SyncViewModel.h
        ui/windowsUI/ViewModels/SyncViewModel.cpp
)

qt_add_resources(SoundLink "icons"
        PREFIX "/icons"
        BASE ui/windowsUI/Resources
        FILES
        ui/windowsUI/Resources/ApplicationIcon/tray_16.png
        ui/windowsUI/Resources/ApplicationIcon/taskbar_20.png
        ui/windowsUI/Resources/ApplicationIcon/taskbar_24.png
        ui/windowsUI/Resources/ApplicationIcon/taskbar_32.png
        ui/windowsUI/Resources/ApplicationIcon/taskbar_40.png
        ui/windowsUI/Resources/ApplicationIcon/taskbar_48.png
        ui/windowsUI/Resources/ApplicationIcon/icon_256.png
)

# The browser extension (MusicPlayer/extension), unpacked on demand by OnlineViewModel::openExtensionFolder.
qt_add_resources(SoundLink "extension"
        PREFIX "/extension"
        BASE ../extension
        FILES
        ../extension/manifest.json
        ../extension/background.js
        ../extension/page.js
        ../extension/relay.js
        ../extension/popup.html
        ../extension/popup.js
)

# Updates, release packages and the bin/ runtime layout (QAppUpdater, git submodule).
# Builds Updater.exe next to SoundLink.exe; targets SoundLink_deploy and SoundLink_package make a standalone
# copy in MusicPlayer/dist and a release zip in MusicPlayer/packages (presets release-dist / release-package).
set(QAPPUPDATER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/QAppUpdater" CACHE PATH "Path to QAppUpdater sources")
if(NOT EXISTS "${QAPPUPDATER_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "QAppUpdater not found in ${QAPPUPDATER_DIR}. Run: git submodule update --init")
endif()
add_subdirectory(${QAPPUPDATER_DIR} "${CMAKE_BINARY_DIR}/QAppUpdater")

qau_setup(SoundLink
        NAME SoundLink
        GITHUB_REPO Stalker72742/MusicPlayer
        ICON ui/windowsUI/Resources/ApplicationIcon/AppIcon.ico
        ACCENT_COLOR "#ECECEC"
        DESCRIPTION "SoundLink music player"
        PROTECTED_PATHS Saved
        RUNTIME_FILES ${FFMPEG_RUNTIME}
        PLUGINS ${SOUNDLINK_PLUGIN_TARGETS}
        QML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/${QML_DIR}"
        DIST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../dist"
        PACKAGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../packages"
)
