import QtQuick
import YaMusic 1.0

Item {
    id: root

    property var controller
    property var authController

    property string currentSection: "home"
    property string currentPageType: "section"
    property string currentDetailId: ""

    property string currentGenreTitle: ""
    property string currentGenreImage: ""
    property string currentGenreColor: ""

    property string currentStationType: ""
    property string currentStationTag: ""

    property var navigationStack: []

    // Страница станции, с которой ушли из раздела: при возврате на этот
    // раздел её можно восстановить, если станция всё ещё активна.
    property var savedStationPages: ({})

    signal pageLoadRequested(string source, var properties)

    readonly property var stationsController:
        root.controller !== null && root.controller !== undefined &&
        root.controller.stationsController !== undefined
            ? root.controller.stationsController
            : null

    Connections {
        target: root.controller
        ignoreUnknownSignals: true

        function onArtistPageRequested(artistId) {
            if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
                window.activeOverlay = window.overlayNone
            }
            root.openArtistPage(artistId)
        }

        function onAlbumPageRequested(albumId) {
            if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
                window.activeOverlay = window.overlayNone
            }
            root.openAlbumPage(albumId)
        }

        function onPlaylistPageRequested() {
            if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
                window.activeOverlay = window.overlayNone
            }
            root.openPlaylistPage()
        }

        function onSearchPageRequested(query) {
            if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
                window.activeOverlay = window.overlayNone
            }
            root.selectSection("search")
        }
    }

    function isActiveStationForRoute(route) {
        if (!route || root.stationsController === null) {
            return false
        }

        const sc = root.stationsController
        const sameStation =
            String(sc.activeStationType || "") === String(route.stationType || "") &&
            String(sc.activeStationTag || "") === String(route.stationTag || "")

        return sameStation && (sc.stationActive || sc.stationLoading)
    }

    function clearSavedStationForSection(section) {
        if (root.savedStationPages[section] === undefined) {
            return
        }

        const next = Object.assign({}, root.savedStationPages)
        delete next[section]
        root.savedStationPages = next
    }

    function saveCurrentStationRoute(section) {
        const next = Object.assign({}, root.savedStationPages)
        next[section] = {
            stationType: root.currentStationType,
            stationTag: root.currentStationTag,
            title: root.currentGenreTitle
        }
        root.savedStationPages = next
    }

    function selectSection(section) {
        if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
            window.activeOverlay = window.overlayNone
        }

        const targetSection = String(section || "home")
        const leavingSection = root.currentSection
        const sameSection = targetSection === leavingSection

        if (sameSection) {
            // Повторный выбор текущего раздела возвращает его корень.
            root.clearSavedStationForSection(leavingSection)
        } else if (root.currentPageType === "station") {
            root.saveCurrentStationRoute(leavingSection)
        } else {
            root.clearSavedStationForSection(leavingSection)
        }

        const saved = !sameSection ? root.savedStationPages[targetSection] : undefined
        if (saved !== undefined && root.isActiveStationForRoute(saved)) {
            root.currentSection = targetSection
            root.currentPageType = "station"
            root.currentDetailId = String(saved.stationType || "") + ":" + String(saved.stationTag || "")
            root.currentStationType = String(saved.stationType || "")
            root.currentStationTag = String(saved.stationTag || "")
            root.currentGenreTitle = String(saved.title || "Станция")
            root.currentGenreImage = ""
            root.currentGenreColor = ""
            root.navigationStack = [{
                type: "section",
                section: targetSection,
                id: ""
            }]

            root.requestPageLoad()
            return
        }

        if (saved !== undefined) {
            root.clearSavedStationForSection(targetSection)
        }

        root.navigationStack = []

        root.currentSection = targetSection
        root.currentPageType = "section"
        root.currentDetailId = ""
        root.currentGenreTitle = ""
        root.currentGenreImage = ""
        root.currentGenreColor = ""
        root.currentStationType = ""
        root.currentStationTag = ""

        root.requestPageLoad()
    }

    function pushPage(pageType, id, extra) {
        const normalizedId = String(id || "").trim()

        if (normalizedId.length === 0) {
            return
        }

        root.navigationStack = root.navigationStack.concat([{
            type: root.currentPageType,
            section: root.currentSection,
            id: root.currentDetailId
        }])

        root.currentPageType = pageType
        root.currentDetailId = normalizedId

        if (extra) {
            root.currentGenreTitle = extra.title || ""
            root.currentGenreImage = extra.image || ""
            root.currentGenreColor = extra.color || ""
            root.currentStationType = extra.stationType || ""
            root.currentStationTag = extra.stationTag || ""
        }

        root.requestPageLoad()
    }

    function openStationPage(stationType, stationTag, title) {
        const type = String(stationType || "").trim()
        const tag = String(stationTag || "").trim()

        if (type.length === 0 || tag.length === 0) {
            return
        }

        // На странице станции другая станция заменяет текущую без
        // дублирования станций в истории, а та же — просто остаётся открытой.
        if (root.currentPageType === "station") {
            const sameStation = root.currentStationType === type && root.currentStationTag === tag
            root.currentStationType = type
            root.currentStationTag = tag
            root.currentDetailId = type + ":" + tag
            root.currentGenreTitle = title || (sameStation ? root.currentGenreTitle : "Станция")
            if (!sameStation) {
                root.requestPageLoad()
            }
            return
        }

        root.navigationStack = root.navigationStack.concat([{
            type: root.currentPageType,
            section: root.currentSection,
            id: root.currentDetailId
        }])

        root.currentPageType = "station"
        root.currentDetailId = type + ":" + tag
        root.currentStationType = type
        root.currentStationTag = tag
        root.currentGenreTitle = title || "Станция"

        root.requestPageLoad()
    }

    function openArtistPage(artistId) {
        root.pushPage("artist", artistId)
    }

    function openAlbumPage(albumId) {
        root.pushPage("album", albumId)
    }

    function openPlaylistPage() {
        // У плейлиста нет id — kind достаёт сам контроллер
        root.navigationStack = root.navigationStack.concat([{
            type: root.currentPageType,
            section: root.currentSection,
            id: root.currentDetailId
        }])

        root.currentPageType = "playlist"
        root.currentDetailId = ""

        root.requestPageLoad()
    }

    function openGenrePage(genreId, title, image, color) {
        root.pushPage("genre", genreId, {
            title: title || "",
            image: image || "",
            color: color || ""
        })
    }

    function goBack() {
        if (root.navigationStack.length === 0) {
            return
        }

        const stack = root.navigationStack.slice()
        const previous = stack.pop()

        root.navigationStack = stack

        root.currentPageType = previous.type || "section"
        root.currentSection = previous.section || "home"
        root.currentDetailId = previous.id || ""

        root.requestPageLoad()
    }

    function requestPageLoad() {
        let properties = {
            controller: root.controller
        }

        if (root.currentPageType === "genre") {
            properties.genreId = root.currentDetailId
            properties.genreTitle = root.currentGenreTitle
            properties.genreImage = root.currentGenreImage
            properties.genreColor = root.currentGenreColor
        } else if (root.currentPageType === "station") {
            properties.stationType = root.currentStationType
            properties.stationTag = root.currentStationTag
            properties.stationTitle = root.currentGenreTitle
        } else if (root.currentPageType === "section" && root.currentSection === "settings") {
            properties.authController = root.authController
        }

        root.pageLoadRequested(root.pageSourceForCurrentPage(), properties)
    }

    function pageSourceForCurrentPage() {
        switch (root.currentPageType) {
            case "artist":
                return "../Pages/ArtistPage.qml"
            case "album":
                return "../Pages/AlbumPage.qml"
            case "playlist":
                return "../Pages/PlaylistPage.qml"
            case "genre":
                return "../Pages/GenrePage.qml"
            case "station":
                return "../Pages/StationPage.qml"
            case "section":
            default:
                return root.pageSourceForSection(root.currentSection)
        }
    }

    function pageSourceForSection(section) {
        switch (section) {
            case "home":
                return "../Pages/HomePage.qml"
            case "search":
                return "../Pages/SearchPage.qml"
            case "wave":
                return "../Pages/MyWavePage.qml"
            case "library":
                return "../Pages/LibraryPage.qml"
            case "liked":
                return "../Pages/LikedTracksPage.qml"
            case "playlists":
                return "../Pages/PlaylistsPage.qml"
            case "releases":
                return "../Pages/ReleasesPage.qml"
            case "genres":
                return "../Pages/GenresPage.qml"
            case "stations":
                return "../Pages/StationsPage.qml"
            case "podcasts":
                return "../Pages/PodcastsPage.qml"
            case "sport":
                return "../Pages/SportPage.qml"
            case "stats":
                return "../Pages/StatisticsPage.qml"
            case "settings":
                return "../Pages/SettingsPage.qml"
            default:
                return "../Pages/HomePage.qml"
        }
    }

    function contextTypeForCurrentPage() {
        switch (root.currentPageType) {
            case "artist":
            case "album":
                return ""
            case "playlist":
                return "playlist"
            case "genre":
                return "home"
            case "section":
            default:
                return root.contextTypeForSection(root.currentSection)
        }
    }

    function contextTypeForSection(section) {
        switch (section) {
            case "wave":
                return ""
            case "library":
                return "library"
            case "home":
            case "search":
            case "playlists":
            case "releases":
            case "genres":
            case "sport":
            case "liked":
            case "stats":
            case "settings":
            default:
                return "home"
        }
    }

    onControllerChanged: {
        if (root.controller !== null && root.controller !== undefined) {
            root.requestPageLoad()
        }
    }

    Component.onCompleted: {
        root.currentSection = "home"
        root.currentPageType = "section"
        root.currentDetailId = ""
        root.currentGenreTitle = ""
        root.currentGenreImage = ""
        root.currentGenreColor = ""
        root.navigationStack = []

        if (root.controller !== null && root.controller !== undefined) {
            root.requestPageLoad()
        }
    }
}