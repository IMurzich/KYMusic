cmake_minimum_required(VERSION 3.21)

project(
        KYMusic
        VERSION 1.0.0
        LANGUAGES CXX
)

# Пути в file(GET_RUNTIME_DEPENDENCIES) нормализуются до подстановки в
# POST_EXCLUDE_REGEXES — иначе на Windows исключения по System32 не
# срабатывают из-за обратных слешей.
if(POLICY CMP0207)
    cmake_policy(SET CMP0207 NEW)
endif()

if(APPLE)
    enable_language(OBJCXX)
endif()

# =============================================================
# Project settings
# =============================================================

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# =============================================================
# Qt & KDE Frameworks 6 (KF6)
# =============================================================

find_package(
        Qt6 6.6
        REQUIRED COMPONENTS
        Quick
        QuickControls2
        Gui
        Widgets
        Network
        Multimedia
)

if(UNIX AND NOT APPLE AND NOT ANDROID)

    find_package(
            Qt6 6.6
            REQUIRED COMPONENTS
            DBus
    )

endif()

# Подключение Extra CMake Modules (ECM), если доступны в системе
find_package(ECM 6.0.0 QUIET NO_MODULE)
if(ECM_FOUND)
    list(PREPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
    include(KDEInstallDirs OPTIONAL)
    include(KDECMakeSettings OPTIONAL)
endif()

# Поиск пакетов KDE Frameworks 6
find_package(KF6Config REQUIRED)
find_package(KF6Kirigami REQUIRED)
if(NOT ANDROID)
    find_package(KF6ColorScheme REQUIRED)
    find_package(KF6CoreAddons REQUIRED)
    find_package(KF6IconThemes REQUIRED)
    find_package(KF6StatusNotifierItem REQUIRED)
    find_package(KF6XmlGui REQUIRED)
    find_package(KF6QQC2DesktopStyle QUIET)
    find_package(KF6Wallet QUIET)
    find_package(KF6GlobalAccel QUIET)
    find_package(KF6Notifications QUIET)
endif()

# Каталог модулей CMake (включая FindTagLib.cmake) — объявляем до
# find_package(TagLib), чтобы модуль был найден по имени.
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# TagLib — запись тегов и вложенного артворка в скачанные файлы.
if(NOT ANDROID)
    find_package(TagLib REQUIRED)
else()
    find_package(TagLib QUIET)
endif()

# Системное хранилище секретов: Keychain на macOS, DPAPI на Windows,
# KWallet и libsecret на Linux. Определения и библиотеки нужны и
# приложению, и тестам, которые компилируют SecretStore.cpp.
add_library(kymusic_secret_backend INTERFACE)

if(APPLE)
    target_link_libraries(
            kymusic_secret_backend
            INTERFACE
            "-framework Security"
    )
elseif(WIN32)
    target_link_libraries(
            kymusic_secret_backend
            INTERFACE
            crypt32
    )
elseif(UNIX AND NOT ANDROID)
    find_package(PkgConfig QUIET)

    if(PkgConfig_FOUND)
        pkg_check_modules(LIBSECRET QUIET IMPORTED_TARGET libsecret-1)
    endif()

    if(LIBSECRET_FOUND)
        target_link_libraries(kymusic_secret_backend INTERFACE PkgConfig::LIBSECRET)
        target_compile_definitions(kymusic_secret_backend INTERFACE YAMUSIC_HAVE_LIBSECRET=1)
        message(STATUS "libsecret найден: Secret Service доступен для хранения токена")
    else()
        message(STATUS "libsecret не найден: Secret Service будет недоступен")
    endif()

    if(KF6Wallet_FOUND)
        target_link_libraries(kymusic_secret_backend INTERFACE KF6::Wallet)
        target_compile_definitions(kymusic_secret_backend INTERFACE HAVE_KF6_WALLET=1)
        message(STATUS "KF6Wallet найден: KWallet доступен для хранения токена")
    else()
        message(STATUS "KF6Wallet не найден: KWallet будет недоступен")
    endif()

    if(LIBSECRET_FOUND OR KF6Wallet_FOUND)
        target_link_libraries(kymusic_secret_backend INTERFACE Qt6::DBus)
    endif()
endif()

qt_standard_project_setup(REQUIRES 6.6)

# =============================================================
# Paths
# =============================================================

set(YAMUSIC_ROOT
        "${CMAKE_CURRENT_SOURCE_DIR}"
)

set(YAMUSIC_QML_ROOT
        "${YAMUSIC_ROOT}/qml"
)

set(YAMUSIC_DATA_ROOT
        "${YAMUSIC_ROOT}/data"
)

set(YAMUSIC_RESOURCES_ROOT
        "${YAMUSIC_ROOT}/resources"
)

# =============================================================
# Icons
# =============================================================

set(YAMUSIC_ICON_ICNS
        "${YAMUSIC_RESOURCES_ROOT}/YaMusic.icns"
)

set(YAMUSIC_ICON_ICO
        "${YAMUSIC_RESOURCES_ROOT}/YaMusic.ico"
)

set(YAMUSIC_ICON_SVG
        "${YAMUSIC_RESOURCES_ROOT}/YaMusic.svg"
)

set(KYMUSIC_ICON_SVG
        "${YAMUSIC_RESOURCES_ROOT}/kymusic.svg"
)

set(KYMUSIC_TRAY_ICON_SVG
        "${YAMUSIC_RESOURCES_ROOT}/kymusic-tray-symbolic.svg"
)

# =============================================================
# Windows icon resource
# =============================================================

if(WIN32 AND EXISTS "${YAMUSIC_ICON_ICO}")

    set(
            YAMUSIC_RC
            "${CMAKE_CURRENT_BINARY_DIR}/YaMusic.rc"
    )

    file(
            WRITE
            "${YAMUSIC_RC}"
            "IDI_ICON1 ICON DISCARDABLE \"${YAMUSIC_ICON_ICO}\"\n"
    )

endif()

# =============================================================
# macOS icon
# =============================================================

if(APPLE AND EXISTS "${YAMUSIC_ICON_ICNS}")

    set_source_files_properties(
            "${YAMUSIC_ICON_ICNS}"
            PROPERTIES
            MACOSX_PACKAGE_LOCATION
            "Resources"
    )

endif()

# =============================================================
# C++ sources
# =============================================================

set(
        YAMUSIC_SOURCES

        main.cpp

        # Core
        src/Core/AppController.cpp
        src/Core/AppController+Catalog.cpp
        src/Core/AppController+Library.cpp
        src/Core/AppController+Personal.cpp
        src/Core/AppController+Playback.cpp
        src/Core/AppController+Search.cpp
        src/Core/AppController+Selection.cpp
        src/Core/AudioQualityController.cpp

        src/Core/AlbumController.cpp
        src/Core/ArtistController.cpp
        src/Core/AccentController.cpp
        src/Core/CrashReporter.cpp
        src/Core/GenreController.cpp
        src/Core/StationStateStore.cpp
        src/Core/MyWaveSessionStore.cpp
        src/Core/TrackStateCodec.cpp
        src/Core/StationsController.cpp
        src/Core/LibraryController.cpp
        src/Core/LyricsController.cpp
        src/Core/PersonalController.cpp
        src/Core/PersonalController+MyWave.cpp
        src/Core/PersonalController+Playback.cpp
        src/Core/PersonalController+RecentlyPlayed.cpp
        src/Core/PersonalController+Recommendations.cpp
        src/Core/PlayerAccentService.cpp
        src/Core/SearchController.cpp
        src/Core/AuthController.cpp
        src/Core/ThemeController.cpp
        src/Core/PlaybackSettingsController.cpp
        src/Core/PreloadController.cpp
        src/Core/UpdateController.cpp
        src/Core/StatsController.cpp
        src/Core/StatsStore.cpp
        src/Core/SleepTimerService.cpp
        src/Core/KdeAudioOutputManager.cpp
        src/Core/OfflineCacheService.cpp
        src/Core/AppConfig.cpp
        src/Core/AudiobookPodcastService.cpp
        src/Core/LocalMusicService.cpp
        src/Core/MiniPlayerSettings.cpp
        src/Core/UiSettings.cpp

        # Models
        src/Models/Account.cpp
        src/Models/PersonalPlaylist.cpp
        src/Models/Playlist.cpp
        src/Models/Track.cpp

        # Download
        src/Download/DownloadService.cpp
        src/Download/TagWriter.cpp

        # Crash (отчёты о падениях)
        src/Crash/CrashHandler.cpp

        # Security (системное хранилище секретов)
        src/Security/SecretStore.cpp

        # Player / playback
        src/Player/PlayerService.cpp
        src/Player/StreamProxy.cpp
        src/Player/TrackCache.cpp
        src/Playback/PlaybackController.cpp
        src/Playback/Preloader.cpp

        # Queue
        src/Queue/QueueService.cpp

        # Media Controls (base + factory)
        src/MediaControls/SystemMediaControls.cpp
        src/MediaControls/MediaControlsFactory.cpp
        src/MediaControls/SystemSleepInhibitor.cpp

        # Yandex
        src/Yandex/AccountParser.cpp
        src/Yandex/Parsers.cpp
        src/Yandex/YandexClient.cpp
        src/Yandex/YandexServiceBase.cpp

        # Yandex Account
        src/Yandex/Account/AccountService.cpp

        # Yandex Auth
        src/Yandex/Auth/YandexAuth.cpp
        src/Yandex/Auth/YandexTokenStorage.cpp

        # Yandex Catalog
        src/Yandex/Catalog/AlbumModel.cpp
        src/Yandex/Catalog/AlbumService.cpp
        src/Yandex/Catalog/AiService.cpp
        src/Yandex/Catalog/ArtistAlbumsModel.cpp
        src/Yandex/Catalog/ArtistModel.cpp
        src/Yandex/Catalog/ArtistService.cpp
        src/Yandex/Catalog/CoverImageProvider.cpp
        src/Yandex/Catalog/CensorService.cpp
        src/Yandex/Catalog/GenreModel.cpp
        src/Yandex/Catalog/GenreService.cpp
        src/Yandex/Catalog/SearchModel.cpp
        src/Yandex/Catalog/SearchParser.cpp
        src/Yandex/Catalog/SearchResult.cpp
        src/Yandex/Catalog/SearchService.cpp
        src/Yandex/Catalog/SearchAlbumsModel.cpp
        src/Yandex/Catalog/SearchArtistsModel.cpp
        src/Yandex/Catalog/SearchPlaylistsModel.cpp
        src/Yandex/Catalog/SimilarArtistsModel.cpp
        src/Yandex/Catalog/SimilarTracksModel.cpp
        src/Yandex/Catalog/StationService.cpp
        src/Yandex/Catalog/GenreStationModel.cpp
        src/Yandex/Catalog/TrackListModelBase.cpp
        src/Yandex/Catalog/TrackService.cpp

        # Yandex Personal
        src/Yandex/Personal/LibraryPlaylistsModel.cpp
        src/Yandex/Personal/LikedAlbumsModel.cpp
        src/Yandex/Personal/LikedArtistsModel.cpp
        src/Yandex/Personal/LikedTracksModel.cpp
        src/Yandex/Personal/LikesService.cpp
        src/Yandex/Personal/MyWaveModel.cpp
        src/Yandex/Personal/NewPlaylistsService.cpp
        src/Yandex/Personal/PersonalLanding.cpp
        src/Yandex/Personal/PersonalPlaylistsModel.cpp
        src/Yandex/Personal/PlaylistModel.cpp
        src/Yandex/Personal/PlaylistService.cpp
        src/Yandex/Personal/RecentListeningModel.cpp
        src/Yandex/Personal/RecentListeningService.cpp
        src/Yandex/Personal/YandexPersonal.cpp

        # Ynison (история прослушивания)
        src/Ynison/WebSocketClient.cpp
        src/Ynison/YnisonClient.cpp
        src/Ynison/YnisonReporter.cpp

        # Update (обновление приложения)
        src/Update/UpdateChecker.cpp
        src/Update/UpdateInstaller.cpp
)

# =============================================================
# Platform-specific sources
# =============================================================

if(NOT ANDROID)
    list(
            APPEND YAMUSIC_SOURCES
            src/Core/KdeTrayController.cpp
            src/Core/KdeMenuManager.cpp
            src/Core/KdeGlobalShortcuts.cpp
            src/Core/SystemPowerWatcher.cpp
            src/MediaControls/KYMusicDBusService.cpp
    )
endif()

if(APPLE)

    list(
            APPEND YAMUSIC_SOURCES
            src/MediaControls/MediaControlsMacOS.mm
    )

    set_source_files_properties(
            src/MediaControls/MediaControlsMacOS.mm
            PROPERTIES
            LANGUAGE
            OBJCXX
    )

elseif(ANDROID)

    list(
            APPEND YAMUSIC_SOURCES
            src/MediaControls/MediaControlsAndroid.cpp
    )

elseif(UNIX)

    list(
            APPEND YAMUSIC_SOURCES
            src/MediaControls/MediaControlsMPRIS.cpp
    )

endif()

if(WIN32)

    list(
            APPEND YAMUSIC_SOURCES
            src/MediaControls/MediaControlsSMTC.cpp
    )

    # C++/WinRT (winrt/*.h) is required for full SMTC and only
    # available when targeting the Windows SDK (MSVC, not MinGW).
    # The projection headers live in the SDK's cppwinrt subfolder,
    # which is NOT in the default INCLUDE path.
    find_path(CPPWINRT_INCLUDE_DIR
        NAMES "winrt/Windows.Media.SystemMediaTransportControls.h"
        HINTS
            "$ENV{WindowsSdkDir}Include/$ENV{WindowsSDKVersion}cppwinrt"
    )

    # Fallback: заголовки лежат в Include/<версия>/cppwinrt. Берём самую
    # новую версию SDK, чтобы не зависеть от WindowsSdkDir/WindowsSDKVersion
    # (в обычной VS/Qt Creator-сборке они не всегда выставлены).
    if(NOT CPPWINRT_INCLUDE_DIR)
        set(_yamusic_cppwinrt_patterns)
        if(DEFINED ENV{WindowsSdkDir} AND NOT "$ENV{WindowsSdkDir}" STREQUAL "")
            list(APPEND _yamusic_cppwinrt_patterns
                "$ENV{WindowsSdkDir}Include/*/cppwinrt")
        endif()
        list(APPEND _yamusic_cppwinrt_patterns
            "C:/Program Files (x86)/Windows Kits/10/Include/*/cppwinrt"
            "C:/Program Files/Windows Kits/10/Include/*/cppwinrt")
        file(GLOB _yamusic_cppwinrt_dirs ${_yamusic_cppwinrt_patterns})
        list(SORT _yamusic_cppwinrt_dirs)
        list(REVERSE _yamusic_cppwinrt_dirs)
        foreach(_candidate IN LISTS _yamusic_cppwinrt_dirs)
            if(EXISTS "${_candidate}/winrt/Windows.Media.SystemMediaTransportControls.h")
                set(CPPWINRT_INCLUDE_DIR "${_candidate}")
                break()
            endif()
        endforeach()
    endif()

    if(NOT CPPWINRT_INCLUDE_DIR)
        message(STATUS "C++/WinRT headers not found — SMTC support will be stubbed out")
    endif()

endif()

# =============================================================
# Executable
# =============================================================

qt_add_executable(
        appYaMusic
        ${YAMUSIC_SOURCES}
)

# Версия приложения из project(): её читает апдейтер, чтобы сравнивать
# с версиями релизов на GitHub.
target_compile_definitions(
        appYaMusic
        PRIVATE
        YAMUSIC_VERSION="${PROJECT_VERSION}"
)

# =============================================================
# Platform resources
# =============================================================

if(WIN32 AND EXISTS "${YAMUSIC_RC}")

    target_sources(
            appYaMusic
            PRIVATE
            "${YAMUSIC_RC}"
    )

endif()

if(WIN32 AND CPPWINRT_INCLUDE_DIR)

    target_compile_definitions(
            appYaMusic
            PRIVATE
            YAMUSIC_HAS_CPPWINRT=1
    )

    target_include_directories(
            appYaMusic
            PRIVATE
            "${CPPWINRT_INCLUDE_DIR}"
    )

    target_link_libraries(
            appYaMusic
            PRIVATE
            windowsapp
    )

endif()

if(APPLE AND EXISTS "${YAMUSIC_ICON_ICNS}")

    target_sources(
            appYaMusic
            PRIVATE
            "${YAMUSIC_ICON_ICNS}"
    )

endif()

# =============================================================
# QML files
#
# Main.qml is located in the project root and is part of
# YAMUSIC_QML_FILES; its QT_RESOURCE_ALIAS ("Main.qml") is
# assigned by the alias loop below.
# =============================================================

set(
        YAMUSIC_QML_FILES

        # Main
        "${YAMUSIC_ROOT}/Main.qml"

        # Components
        "${YAMUSIC_QML_ROOT}/Components/AmbientGlow.qml"
        "${YAMUSIC_QML_ROOT}/Components/SearchBar.qml"
        "${YAMUSIC_QML_ROOT}/Components/Sidebar.qml"
        "${YAMUSIC_QML_ROOT}/Components/StatusBar.qml"
        "${YAMUSIC_QML_ROOT}/Components/NowPlayingBar.qml"
        "${YAMUSIC_QML_ROOT}/Components/EntityLink.qml"
        "${YAMUSIC_QML_ROOT}/Components/ArtistLinks.qml"
        "${YAMUSIC_QML_ROOT}/Components/LyricsView.qml"
        "${YAMUSIC_QML_ROOT}/Components/TrackRow.qml"
        "${YAMUSIC_QML_ROOT}/Components/TrackContextMenu.qml"
        "${YAMUSIC_QML_ROOT}/Components/Badge.qml"
        "${YAMUSIC_QML_ROOT}/Components/Icon.qml"
        "${YAMUSIC_QML_ROOT}/Components/PlayerTip.qml"
        "${YAMUSIC_QML_ROOT}/Components/KdeMediaCard.qml"
        "${YAMUSIC_QML_ROOT}/Components/PlaylistCard.qml"
        "${YAMUSIC_QML_ROOT}/Components/PlaylistPicker.qml"
        "${YAMUSIC_QML_ROOT}/Components/UpdateDialog.qml"
        "${YAMUSIC_QML_ROOT}/Components/CrashReportsDialog.qml"
        "${YAMUSIC_QML_ROOT}/Components/MiniPlayer.qml"

        # Pages
        "${YAMUSIC_QML_ROOT}/Pages/ReleasesPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/StationPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/HomePage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/SettingsPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/SearchPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/MyWavePage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/LibraryPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/LikedTracksPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/AlbumPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/ArtistPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/PlaylistPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/PlaylistsPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/GenresPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/GenrePage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/SportPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/StationsPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/PodcastsPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/LoginPage.qml"
        "${YAMUSIC_QML_ROOT}/Pages/StatisticsPage.qml"

        # Home
        "${YAMUSIC_QML_ROOT}/Home/PersonalPlaylistsSection.qml"
        "${YAMUSIC_QML_ROOT}/Home/PlaylistView.qml"

        # My Wave
        "${YAMUSIC_QML_ROOT}/MyWave/MyWaveSection.qml"

        # Context
        "${YAMUSIC_QML_ROOT}/Context/ContextPanelArtist.qml"
        "${YAMUSIC_QML_ROOT}/Context/ContextPanelAlbum.qml"
        "${YAMUSIC_QML_ROOT}/Context/ContextPanelLibrary.qml"
        "${YAMUSIC_QML_ROOT}/Context/ContextPanelPlaylist.qml"

        # Layout
        "${YAMUSIC_QML_ROOT}/Layout/ContextPanel.qml"
        "${YAMUSIC_QML_ROOT}/Layout/MainLayout.qml"
        "${YAMUSIC_QML_ROOT}/Layout/TopBar.qml"
        "${YAMUSIC_QML_ROOT}/Layout/NavigationController.qml"

        # Theme
        "${YAMUSIC_QML_ROOT}/Theme/AppTheme.qml"
)

# =============================================================
# QML resource aliases
#
# Алиас каждого QML-файла равен его пути относительно каталога
# qml/ (например "Components/SearchBar.qml"). Main.qml лежит в
# корне проекта, поэтому его алиас — просто "Main.qml".
# Раньше это задавалось 43 ручными блоками
# set_source_files_properties — теперь один цикл, и новый
# QML-файл достаточно добавить в YAMUSIC_QML_FILES.
# =============================================================

foreach(qml_file IN LISTS YAMUSIC_QML_FILES)
    if(qml_file STREQUAL "${YAMUSIC_ROOT}/Main.qml")
        set(qml_alias "Main.qml")
    else()
        file(RELATIVE_PATH qml_alias "${YAMUSIC_QML_ROOT}" "${qml_file}")
    endif()
    set_source_files_properties(
            "${qml_file}"
            PROPERTIES
            QT_RESOURCE_ALIAS
            "${qml_alias}"
    )
endforeach()

# Singleton-метка — единственное свойство, которое цикл не задаёт.
set_source_files_properties(
        "${YAMUSIC_QML_ROOT}/Theme/AppTheme.qml"
        PROPERTIES
        QT_QML_SINGLETON_TYPE TRUE
)

# =============================================================
# CSV & Icon resources
# =============================================================

set(
        YAMUSIC_GENRE_PLAYLISTS_CSV
        "${YAMUSIC_DATA_ROOT}/genre_playlists.csv"
)

set_source_files_properties(
        "${YAMUSIC_GENRE_PLAYLISTS_CSV}"
        PROPERTIES
        QT_RESOURCE_ALIAS
        "genre_playlists.csv"
)

set_source_files_properties(
        "${KYMUSIC_ICON_SVG}"
        PROPERTIES
        QT_RESOURCE_ALIAS
        "kymusic.svg"
)

set_source_files_properties(
        "${KYMUSIC_TRAY_ICON_SVG}"
        PROPERTIES
        QT_RESOURCE_ALIAS
        "kymusic-tray-symbolic.svg"
)

set_source_files_properties(
        "${YAMUSIC_ICON_SVG}"
        PROPERTIES
        QT_RESOURCE_ALIAS
        "YaMusic.svg"
)

qt_add_resources(
        appYaMusic
        "kymusic_icons"
        PREFIX
        "/"
        FILES
        "${KYMUSIC_ICON_SVG}"
        "${KYMUSIC_TRAY_ICON_SVG}"
        "${YAMUSIC_ICON_SVG}"
)

# =============================================================
# QML module
# =============================================================

qt_add_qml_module(
        appYaMusic

        URI
        YaMusic

        VERSION
        1.0

        RESOURCE_PREFIX
        "/qt/qml"

        RESOURCES
        "${YAMUSIC_GENRE_PLAYLISTS_CSV}"
        "${KYMUSIC_ICON_SVG}"
        "${KYMUSIC_TRAY_ICON_SVG}"
        "${YAMUSIC_ICON_SVG}"

        QML_FILES
        ${YAMUSIC_QML_FILES}
)

# =============================================================
# Output name
# =============================================================

if(UNIX AND NOT APPLE)

    set(
            YAMUSIC_OUTPUT_NAME
            "kymusic"
    )

else()

    set(
            YAMUSIC_OUTPUT_NAME
            "kymusic"
    )

endif()

# =============================================================
# Target properties
# =============================================================

set_target_properties(
        appYaMusic
        PROPERTIES

        OUTPUT_NAME
        "${YAMUSIC_OUTPUT_NAME}"

        MACOSX_BUNDLE
        TRUE

        MACOSX_BUNDLE_BUNDLE_NAME
        "KYMusic"

        MACOSX_BUNDLE_BUNDLE_VERSION
        "${PROJECT_VERSION}"

        MACOSX_BUNDLE_SHORT_VERSION_STRING
        "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}"

        MACOSX_BUNDLE_GUI_IDENTIFIER
        "org.kde.kymusic"

        WIN32_EXECUTABLE
        TRUE
)

if(ANDROID)
    set_target_properties(
            appYaMusic
            PROPERTIES
            QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
            QT_ANDROID_TARGET_SDK_VERSION 34
            QT_ANDROID_MIN_SDK_VERSION 26
            QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
            QT_ANDROID_VERSION_CODE 1
    )
endif()

# =============================================================
# macOS bundle icon
# =============================================================

if(APPLE AND EXISTS "${YAMUSIC_ICON_ICNS}")

    set_target_properties(
            appYaMusic
            PROPERTIES

            MACOSX_BUNDLE_ICON_FILE
            "YaMusic.icns"
    )

endif()

# =============================================================
# Libraries
# =============================================================

target_link_libraries(
        appYaMusic
        PRIVATE

        Qt6::Quick
        Qt6::QuickControls2
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
        Qt6::Multimedia

        KF6::Kirigami
        KF6::ConfigCore
)

if(NOT ANDROID)
    target_link_libraries(
            appYaMusic
            PRIVATE

            KF6::ColorScheme
            KF6::CoreAddons
            KF6::IconThemes
            KF6::StatusNotifierItem
            KF6::XmlGui
    )
    target_compile_definitions(appYaMusic PRIVATE HAVE_KF6_COLORSCHEME=1)

    if(KF6GlobalAccel_FOUND)
        target_link_libraries(appYaMusic PRIVATE KF6::GlobalAccel)
        target_compile_definitions(appYaMusic PRIVATE HAVE_KF6_GLOBALACCEL=1)
    endif()

    if(KF6Notifications_FOUND)
        target_link_libraries(appYaMusic PRIVATE KF6::Notifications)
        target_compile_definitions(appYaMusic PRIVATE HAVE_KF6_NOTIFICATIONS=1)
    endif()
endif()

if(TagLib_FOUND)
    target_link_libraries(
            appYaMusic
            PRIVATE
            TagLib::TagLib
    )
    target_compile_definitions(appYaMusic PRIVATE HAVE_TAGLIB=1)
endif()

target_link_libraries(
        appYaMusic
        PRIVATE
        kymusic_secret_backend
)

# =============================================================
# Platform-specific libraries
# =============================================================

if(APPLE)

    target_link_libraries(
            appYaMusic
            PRIVATE
            "-framework MediaPlayer"
            "-framework Cocoa"
    )

endif()

if(UNIX AND NOT APPLE AND NOT ANDROID)

    target_link_libraries(
            appYaMusic
            PRIVATE
            Qt6::DBus
    )

endif()

# =============================================================
# Install target
# =============================================================

set(
        YAMUSIC_RUNTIME_DESTINATION
        bin
)

if(WIN32)

    # windeployqt копирует только Qt: сторонние DLL (tag.dll из TagLib и его
    # zlib — z.dll) в portable-сборку не попадают, и приложение на чистой
    # машине не стартует. Ставим их вместе с exe, разрешая зависимости по
    # каталогу сборки (там CMake уже разложил DLL) и по bin из vcpkg.
    set(
            YAMUSIC_RUNTIME_DEPENDENCY_DIRS
            "$<TARGET_FILE_DIR:appYaMusic>"
    )

    if(TagLib_RUNTIME_DIR)
        list(APPEND YAMUSIC_RUNTIME_DEPENDENCY_DIRS "${TagLib_RUNTIME_DIR}")
    endif()

    install(
            TARGETS
            appYaMusic

            RUNTIME_DEPENDENCIES
            DIRECTORIES
            ${YAMUSIC_RUNTIME_DEPENDENCY_DIRS}
            PRE_EXCLUDE_REGEXES
            "api-ms-"
            "ext-ms-"
            ".*[Qq][Tt]6.*\\.dll"
            POST_EXCLUDE_REGEXES
            ".*[Ss]ystem32[/\\\\].*"
            ".*[Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\][Ss][Yy][Ss][Ww][Oo][Ww]64[/\\\\].*"

            RUNTIME
            DESTINATION
            "${YAMUSIC_RUNTIME_DESTINATION}"
    )

else()

    install(
            TARGETS
            appYaMusic

            BUNDLE
            DESTINATION
            .

            RUNTIME
            DESTINATION
            "${YAMUSIC_RUNTIME_DESTINATION}"
    )

endif()

# =============================================================
# Linux desktop entry and icon
# =============================================================

if(UNIX AND NOT APPLE AND NOT ANDROID)

    set(
            YAMUSIC_DESKTOP_FILE
            "${CMAKE_CURRENT_BINARY_DIR}/org.kde.kymusic.desktop"
    )

    file(
            WRITE
            "${YAMUSIC_DESKTOP_FILE}"

            "[Desktop Entry]\n"
            "Type=Application\n"
            "Name=KYMusic\n"
            "GenericName=Music Player\n"
            "Comment=Native KDE music player client for Yandex Music\n"
            "Exec=kymusic\n"
            "Icon=kymusic\n"
            "Terminal=false\n"
            "Categories=Qt;KDE;AudioVideo;Audio;Player;Music;\n"
    )

    install(
            FILES
            "${YAMUSIC_DESKTOP_FILE}"

            DESTINATION
            share/applications
    )

    # =========================================================
    # Linux icon
    # =========================================================

    if(EXISTS "${KYMUSIC_ICON_SVG}")

        install(
                FILES
                "${KYMUSIC_ICON_SVG}"

                DESTINATION
                share/icons/hicolor/scalable/apps

                RENAME
                kymusic.svg
        )

    endif()

    if(EXISTS "${KYMUSIC_TRAY_ICON_SVG}")

        install(
                FILES
                "${KYMUSIC_TRAY_ICON_SVG}"

                DESTINATION
                share/icons/hicolor/scalable/status

                RENAME
                kymusic-tray-symbolic.svg
        )

    endif()

endif()

# =============================================================
# Qt deployment
#
# Qt libraries, plugins and QML modules are copied into
# the installation tree so the user does not need Qt installed.
# =============================================================

if(WIN32 OR APPLE)
  # Windows / macOS: штатный скрипт (сам выбирает windeployqt/macdeployqt
  # с правильными путями и расширением исполняемого файла).
  qt_generate_deploy_qml_app_script(
          TARGET
          appYaMusic

          OUTPUT_SCRIPT
          deploy_script

          NO_UNSUPPORTED_PLATFORM_ERROR
  )
  install(
          SCRIPT
          "${deploy_script}"
  )
endif()

# Установка Plasmoid виджета для KDE Plasma 6
if(NOT ANDROID)
    install(DIRECTORY plasmoid/
            DESTINATION "${KDE_INSTALL_DATADIR}/plasma/plasmoids/org.kde.kymusic.plasmoid"
            FILES_MATCHING
            PATTERN "*.qml"
            PATTERN "*.json"
            PATTERN "*.xml"
    )
endif()

# =============================================================
# Tests
#
# Запуск: ctest --test-dir build
# =============================================================

if(NOT ANDROID)

enable_testing()

find_package(
        Qt6 6.6
        REQUIRED COMPONENTS
        Test
)

qt_add_executable(
        tst_track_cache
        tests/tst_track_cache.cpp
        src/Player/TrackCache.cpp
)

set_target_properties(
        tst_track_cache
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_track_cache
        PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(
        NAME track_cache
        COMMAND tst_track_cache
)

qt_add_executable(
        tst_crossfade
        tests/tst_crossfade.cpp
)

set_target_properties(
        tst_crossfade
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_crossfade
        PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(
        NAME crossfade
        COMMAND tst_crossfade
)

qt_add_executable(
        tst_audio_output_policy
        tests/tst_audio_output_policy.cpp
)

set_target_properties(
        tst_audio_output_policy
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_audio_output_policy
        PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(
        NAME audio_output_policy
        COMMAND tst_audio_output_policy
)

qt_add_executable(
        tst_station_state
        tests/tst_station_state.cpp
        src/Core/StationStateStore.cpp
        src/Core/TrackStateCodec.cpp
        src/Queue/QueueService.cpp
)

set_target_properties(
        tst_station_state
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_include_directories(
        tst_station_state
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        tst_station_state
        PRIVATE
        Qt6::Core
        KF6::ConfigCore
        Qt6::Test
)

add_test(
        NAME station_state
        COMMAND tst_station_state
)

qt_add_executable(
        tst_my_wave_session
        tests/tst_my_wave_session.cpp
        src/Core/MyWaveSessionStore.cpp
        src/Core/TrackStateCodec.cpp
)

set_target_properties(
        tst_my_wave_session
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_include_directories(
        tst_my_wave_session
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        tst_my_wave_session
        PRIVATE
        Qt6::Core
        KF6::ConfigCore
        Qt6::Test
)

add_test(
        NAME my_wave_session
        COMMAND tst_my_wave_session
)

qt_add_executable(
        tst_app_config
        tests/tst_app_config.cpp
        src/Core/AppConfig.cpp
)

set_target_properties(
        tst_app_config
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_include_directories(
        tst_app_config
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        tst_app_config
        PRIVATE
        Qt6::Core
        Qt6::Test
        KF6::ConfigCore
)

add_test(
        NAME app_config
        COMMAND tst_app_config
)

qt_add_executable(
        tst_stats_store
        tests/tst_stats_store.cpp
        src/Core/AppConfig.cpp
        src/Core/StatsStore.cpp
)

set_target_properties(
        tst_stats_store
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_include_directories(
        tst_stats_store
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        tst_stats_store
        PRIVATE
        Qt6::Core
        Qt6::Test
        KF6::ConfigCore
)

add_test(
        NAME stats_store
        COMMAND tst_stats_store
)

qt_add_executable(
        tst_crash_report
        tests/tst_crash_report.cpp
        src/Crash/CrashHandler.cpp
        src/Core/CrashReporter.cpp
        src/Core/AppConfig.cpp
)

set_target_properties(
        tst_crash_report
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_crash_report
        PRIVATE
        Qt6::Core
        KF6::ConfigCore
        Qt6::Gui
        Qt6::Test
)

add_test(
        NAME crash_report
        COMMAND tst_crash_report
)

qt_add_executable(
        tst_playback_repeat
        tests/tst_playback_repeat.cpp
        src/Queue/QueueService.cpp
        src/Models/Track.cpp
)

set_target_properties(
        tst_playback_repeat
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_playback_repeat
        PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(
        NAME playback_repeat
        COMMAND tst_playback_repeat
)

qt_add_executable(
        tst_playlist_cover
        tests/tst_playlist_cover.cpp
        src/Yandex/Parsers.cpp
        src/Yandex/Personal/LibraryPlaylistsModel.cpp
)

set_target_properties(
        tst_playlist_cover
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_playlist_cover
        PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(
        NAME playlist_cover
        COMMAND tst_playlist_cover
)

qt_add_executable(
        tst_stage3_services
        tests/tst_stage3_services.cpp
        src/MediaControls/SystemMediaControls.cpp
        src/Player/PlayerService.cpp
)

set_target_properties(
        tst_stage3_services
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_include_directories(
        tst_stage3_services
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(
        tst_stage3_services
        PRIVATE
        Qt6::Core
        Qt6::Multimedia
        Qt6::Test
)

add_test(
        NAME stage3_services
        COMMAND tst_stage3_services
)

qt_add_executable(
        tst_secret_store
        tests/tst_secret_store.cpp
        src/Security/SecretStore.cpp
        src/Core/AppConfig.cpp
)

set_target_properties(
        tst_secret_store
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_secret_store
        PRIVATE
        Qt6::Core
        KF6::ConfigCore
        Qt6::Test
        kymusic_secret_backend
)

add_test(
        NAME secret_store
        COMMAND tst_secret_store
)

qt_add_executable(
        tst_token_storage
        tests/tst_token_storage.cpp
        src/Yandex/Auth/YandexTokenStorage.cpp
        src/Security/SecretStore.cpp
        src/Core/AppConfig.cpp
)

set_target_properties(
        tst_token_storage
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_token_storage
        PRIVATE
        Qt6::Core
        KF6::ConfigCore
        Qt6::Test
        kymusic_secret_backend
)

add_test(
        NAME token_storage
        COMMAND tst_token_storage
)

qt_add_executable(
        tst_url_security
        tests/tst_url_security.cpp
        src/Yandex/YandexClient.cpp
        src/Yandex/AccountParser.cpp
        src/Yandex/Catalog/SearchParser.cpp
        src/Yandex/Parsers.cpp
        src/Ynison/YnisonClient.cpp
        src/Ynison/WebSocketClient.cpp
)

set_target_properties(
        tst_url_security
        PROPERTIES
        MACOSX_BUNDLE FALSE
        WIN32_EXECUTABLE FALSE
)

target_link_libraries(
        tst_url_security
        PRIVATE
        Qt6::Core
        Qt6::Network
        Qt6::Test
)

add_test(
        NAME url_security
        COMMAND tst_url_security
)

endif()
