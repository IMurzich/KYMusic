import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import YaMusic 1.0

Item {
    id: root

    property var controller
    property var authController
    property bool sidebarVisible: true
    readonly property bool effectiveSidebarVisible: (typeof window !== "undefined" && window.isMobileMode) ? false : root.sidebarVisible

    readonly property int topBarHeight: ((typeof window !== "undefined" && window.isMobileMode) && !root.canGoBack) ? 0 : ((typeof window !== "undefined" && window.isMobileMode) ? 48 : 68)
    readonly property int sidebarWidth: sidebar.implicitWidth
    readonly property int contextPanelWidth: 0

    readonly property string currentSection:
        navigationController.currentSection

    signal crashReportsRequested()
    signal settingsRequested()

    readonly property string currentPageType:
        navigationController.currentPageType

    readonly property bool canGoBack:
        navigationController.navigationStack.length > 0 &&
        navigationController.currentPageType !== "section"

    readonly property bool contextPanelVisible: false

    readonly property string contextType:
        navigationController.contextTypeForCurrentPage()

    readonly property var stationsController:
        root.controller !== null && root.controller !== undefined &&
        root.controller.stationsController !== undefined
            ? root.controller.stationsController
            : null

    NavigationController {
        id: navigationController
        controller: root.controller
        authController: root.authController
    }

    property bool isRefreshing: false

    Timer {
        id: refreshTimer
        interval: 1200
        repeat: false
        onTriggered: root.isRefreshing = false
    }

    function selectSection(section) {
        navigationController.selectSection(section)
    }

    function refreshCurrentPage() {
        if (root.currentSection === "wave") {
            if (root.controller) {
                root.controller.refreshMyWave()
            }
            return
        }
        navigationController.selectSection(root.currentSection)
    }

    function openStationPage(stationType, stationTag, title) {
        navigationController.openStationPage(stationType, stationTag, title)
    }

    function openMenu(targetItem) {
        topBar.openMenu(targetItem)
    }

    function triggerRefresh() {
        if (!root.controller) return
        root.isRefreshing = true
        refreshTimer.restart()
        if (root.currentSection === "home") {
            if (root.controller.personalController) {
                root.controller.personalController.loadRecommendations()
                root.controller.personalController.loadWheel()
            }
        } else if (root.currentSection === "wave") {
            root.controller.refreshMyWave()
        } else if (root.currentSection === "library" || root.currentSection === "liked" || root.currentSection === "playlists") {
            root.controller.loadLibrary()
            root.controller.loadLikedTracks()
            root.controller.loadLikedAlbums()
            root.controller.loadLikedArtists()
        } else if (root.currentSection === "stations" || root.currentSection === "genres" || root.currentSection === "releases") {
            if (root.controller.stationsController) root.controller.stationsController.loadStations()
            if (root.controller.genreController) root.controller.genreController.loadGenres()
            if (root.controller.personalController) root.controller.personalController.loadRecommendations()
        }
    }

    Rectangle {
        anchors.fill: parent
        color: AppTheme.backgroundPrimary
    }

    // ---- Боковой сайдбар (как в mashiro) ----
    Sidebar {
        id: sidebar

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.bottom: parent.bottom

        visible: root.effectiveSidebarVisible
        width: root.effectiveSidebarVisible ? sidebar.implicitWidth : 0

        currentSection: root.currentSection
        stationActive: root.stationsController !== null ? root.stationsController.stationActive : false
        trackWaveActive: root.stationsController !== null ? root.stationsController.trackWaveActive : false
        stationPageActive: root.currentPageType === "station"
        activeStationType: root.stationsController !== null ? root.stationsController.activeStationType : ""
        activeStationTag: root.stationsController !== null ? root.stationsController.activeStationTag : ""
        activeStationTitle: root.stationsController !== null ? root.stationsController.activeStationTitle : ""

        onSectionSelected: function(section) {
            navigationController.selectSection(section)
        }

        onStationOpenRequested: {
            if (root.stationsController !== null) {
                navigationController.openStationPage(
                    root.stationsController.activeStationType,
                    root.stationsController.activeStationTag,
                    root.stationsController.activeStationTitle
                )
            }
        }
    }

    TopBar {
        id: topBar

        anchors.top: parent.top
        anchors.left: root.effectiveSidebarVisible ? sidebar.right : parent.left
        anchors.right: parent.right

        height: root.topBarHeight

        controller: root.controller
        authController: root.authController
        currentSection: root.currentSection
        canGoBack: root.canGoBack

        onBackRequested: navigationController.goBack()
        onCrashReportsRequested: root.crashReportsRequested()
    }

    Row {
        anchors.top: topBar.bottom
        anchors.left: root.effectiveSidebarVisible ? sidebar.right : parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        spacing: 0

        Item {
            id: mainArea

            width: parent.width
            height: parent.height
            clip: true

            Flickable {
                id: contentScrollView

                anchors.fill: parent
                anchors.topMargin: (typeof window !== "undefined" && window.isMobileMode) ? 0 : Kirigami.Units.largeSpacing
                anchors.leftMargin: (typeof window !== "undefined" && window.isMobileMode) ? 10 : (Kirigami.Units.largeSpacing * 2)
                anchors.rightMargin: (typeof window !== "undefined" && window.isMobileMode) ? 10 : Kirigami.Units.smallSpacing

                clip: true
                boundsBehavior: (typeof window !== "undefined" && window.isMobileMode) ? Flickable.DragOverBounds : Flickable.StopAtBounds

                onMovementEnded: {
                    if ((typeof window !== "undefined" && window.isMobileMode) && contentY <= -50 && !root.isRefreshing) {
                        root.triggerRefresh()
                    }
                }

                readonly property bool pageIsFillHeight:
                    pageLoader.item !== null && pageLoader.item !== undefined &&
                    pageLoader.item.fillHeight === true

                ScrollBar.vertical: ScrollBar {
                    id: contentScrollBar
                    readonly property bool isMobile: (typeof window !== "undefined" && window.isMobileMode)
                    policy: contentScrollView.pageIsFillHeight
                        ? ScrollBar.AlwaysOff
                        : ScrollBar.AsNeeded
                    implicitWidth: isMobile ? 3 : 10
                    interactive: !isMobile
                    opacity: isMobile ? (active ? 0.5 : 0) : 1.0
                    Behavior on opacity { NumberAnimation { duration: 200 } }
                }

                contentWidth: width
                contentHeight: contentScrollView.pageIsFillHeight
                    ? height
                    : Math.max(pageLoader.height + bottomContentSpacer.height, height)

                Loader {
                    id: pageLoader

                    width: contentScrollView.width - (!contentScrollView.pageIsFillHeight && contentScrollBar.visible && !contentScrollBar.isMobile
                        ? (contentScrollBar.width + Kirigami.Units.largeSpacing)
                        : (contentScrollBar.isMobile ? 0 : Kirigami.Units.largeSpacing))

                    // Страницы, которым нужна вся высота области просмотра,
                    // берут её отсюда: считать её из item.implicitHeight нельзя —
                    // страница сама тянется за родителем и получается цикл,
                    // из-за которого высота схлопывается в ноль.
                    height: item && item.fillHeight !== true
                        ? item.implicitHeight
                        : contentScrollView.height

                    // Ширина именно биндингом: при разворачивании окна
                    // страница должна переехать вместе с ней.
                    onLoaded: {
                        if (item) {
                            item.width = Qt.binding(function() {
                                return pageLoader.width
                            })
                        }
                    }
                }

                Item {
                    id: bottomContentSpacer

                    width: pageLoader.width
                    height: contentScrollView.pageIsFillHeight ? 0 : 40
                    y: pageLoader.height
                }
            }

            // Индикатор Pull-to-Refresh для Plasma Mobile
            Item {
                id: pullIndicator
                visible: (typeof window !== "undefined" && window.isMobileMode) && (contentScrollView.contentY < -10 || root.isRefreshing)
                anchors.horizontalCenter: parent.horizontalCenter
                y: root.isRefreshing ? 12 : Math.max(-40, -contentScrollView.contentY - 44)
                z: 99
                width: 140
                height: 36

                Rectangle {
                    anchors.fill: parent
                    radius: 18
                    color: Kirigami.Theme.backgroundColor
                    border.color: Kirigami.Theme.focusColor
                    border.width: 1
                    opacity: 0.95

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 8

                        Kirigami.Icon {
                            visible: !root.isRefreshing
                            source: "view-refresh"
                            implicitWidth: 18
                            implicitHeight: 18
                            rotation: Math.min(360, Math.max(0, (-contentScrollView.contentY - 10) * 5))
                        }

                        BusyIndicator {
                            visible: root.isRefreshing
                            running: root.isRefreshing
                            implicitWidth: 18
                            implicitHeight: 18
                        }

                        Label {
                            text: root.isRefreshing ? qsTr("Обновление...") : (contentScrollView.contentY <= -50 ? qsTr("Отпустите") : qsTr("Потяните"))
                            font.pixelSize: 11
                            font.bold: true
                            color: Kirigami.Theme.textColor
                        }
                    }
                }

                Behavior on y {
                    NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
                }
            }
        }
    }

    Connections {
        target: navigationController

        function onPageLoadRequested(source, properties) {
            pageLoader.setSource(source, properties)
        }
    }

    // Страницы разделов не знают про NavigationController, поэтому сообщают о навигации сигналами
    Connections {
        target: root.currentPageType === "section" &&
                (root.currentSection === "home" || root.currentSection === "genres" ||
                 root.currentSection === "library" || root.currentSection === "liked" ||
                 root.currentSection === "stations")
            ? pageLoader.item
            : null

        ignoreUnknownSignals: true

        function onGenresRequested() {
            navigationController.selectSection("genres")
        }

        function onPlaylistsRequested() {
            navigationController.selectSection("playlists")
        }

        function onSportRequested() {
            navigationController.selectSection("sport")
        }

        function onMyPlaylistsRequested() {
            navigationController.selectSection("library")
        }

        function onWaveRequested() {
            navigationController.selectSection("wave")
        }

        function onReleasesRequested() {
            navigationController.selectSection("releases")
        }

        function onLikedRequested() {
            navigationController.selectSection("liked")
        }

        function onSearchRequested() {
            navigationController.selectSection("search")
        }

        function onStationPageRequested(stationType, stationTag, title) {
            navigationController.openStationPage(stationType, stationTag, title)
        }

        function onGenreRequested(genreId, title, image, color, subGenres) {
            navigationController.openGenrePage(genreId, title, image, color)
        }
    }
}