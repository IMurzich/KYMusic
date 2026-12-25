import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import YaMusic 1.0

QQC2.Page {
    id: root

    property string currentSection: "home"
    property bool stationActive: false
    property bool trackWaveActive: false
    property bool stationPageActive: false
    property string activeStationType: ""
    property string activeStationTag: ""
    property string activeStationTitle: ""

    readonly property var uiSettings:
        (typeof window !== "undefined" && window.uiSettings) ? window.uiSettings : null
    readonly property bool showSearchSetting: uiSettings ? uiSettings.showSearch : true
    readonly property bool showWaveSetting: uiSettings ? uiSettings.showWave : true
    readonly property bool showReleasesSetting: uiSettings ? uiSettings.showReleases : true
    readonly property bool showGenresSetting: uiSettings ? uiSettings.showGenres : true
    readonly property bool showStationsSetting: uiSettings ? uiSettings.showStations : true
    readonly property bool showPodcastsSetting: uiSettings ? uiSettings.showPodcasts : true
    readonly property bool showPlaylistsSetting: uiSettings ? uiSettings.showPlaylists : true
    readonly property bool showSportSetting: uiSettings ? uiSettings.showSport : true
    readonly property bool showLikedSetting: uiSettings ? uiSettings.showLiked : true
    readonly property bool showStatsSetting: uiSettings ? uiSettings.showStats : true

    readonly property bool compactMode: uiSettings ? uiSettings.sidebarCompact : false
    property int sidebarWidth: compactMode ? 56 : 220

    signal sectionSelected(string section)

    signal stationOpenRequested()

    implicitWidth: root.sidebarWidth
    width: root.sidebarWidth

    Kirigami.Theme.inherit: true
    Kirigami.Theme.colorSet: Kirigami.Theme.Window

    function buildModel() {
        let items = []
        items.push({ title: qsTr("Главная"), section: "home", iconName: "go-home" })
        // Ссылка на станцию остаётся видимой, пока пользователь просто
        // открыл другую вкладку: имя станции не должно пропадать до
        // фактического запуска не-станционного воспроизведения.
        const hasStation = root.activeStationType.length > 0 && root.activeStationTag.length > 0
        const hasWave = root.trackWaveActive && root.activeStationTitle.length > 0
        if (hasStation || hasWave) {
            items.push({
                title: root.activeStationTitle.length > 0
                    ? (hasStation ? qsTr("Станция: %1").arg(root.activeStationTitle)
                                  : qsTr("Волна по треку: %1").arg(root.activeStationTitle))
                    : qsTr("Текущая станция"),
                section: hasStation ? "__active_station__" : "wave",
                iconName: hasStation ? "radio" : "network-wireless",
                stationLink: hasStation
            })
        }
        if (showSearchSetting) items.push({ title: qsTr("Поиск"), section: "search", iconName: "edit-find" })
        if (showWaveSetting) items.push({ title: qsTr("Моя волна"), section: "wave", iconName: "network-wireless" })
        items.push({ title: qsTr("Медиатека"), section: "library", iconName: "folder-music-symbolic" })
        if (showPlaylistsSetting) items.push({ title: qsTr("Плейлисты"), section: "playlists", iconName: "view-media-playlist" })
        if (showReleasesSetting) items.push({ title: qsTr("Новые релизы"), section: "releases", iconName: "view-media-recent" })
        if (showGenresSetting) items.push({ title: qsTr("Жанры"), section: "genres", iconName: "view-media-genre" })
        if (showStationsSetting) items.push({ title: qsTr("Станции"), section: "stations", iconName: "radio" })
        if (showPodcastsSetting) items.push({ title: qsTr("Подкасты"), section: "podcasts", iconName: "podcast-amarok" })
        if (showSportSetting) items.push({ title: qsTr("Спорт"), section: "sport", iconName: "chronometer" })
        return items
    }

    readonly property var sidebarItems: {
        root.compactMode
        root.stationActive
        root.trackWaveActive
        root.stationPageActive
        root.activeStationType
        root.activeStationTag
        root.activeStationTitle
        showSearchSetting
        showWaveSetting
        showReleasesSetting
        showGenresSetting
        showStationsSetting
        showPodcastsSetting
        showPlaylistsSetting
        showSportSetting
        showLikedSetting
        showStatsSetting
        return root.buildModel()
    }

    QQC2.ScrollView {
        anchors.fill: parent

        ListView {
            id: listView
            anchors.fill: parent
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            model: root.sidebarItems

            delegate: Item {
                id: delegateItem
                required property var modelData

                readonly property bool isHeader: delegateItem.modelData.sectionHeader !== undefined
                width: ListView.view.width
                height: isHeader ? (root.compactMode ? 0 : sectionHeader.implicitHeight) : (root.compactMode ? 48 : itemDelegate.implicitHeight)
                visible: isHeader ? !root.compactMode : true

                Kirigami.ListSectionHeader {
                    id: sectionHeader
                    anchors.fill: parent
                    visible: delegateItem.isHeader && !root.compactMode
                    text: delegateItem.isHeader ? (delegateItem.modelData.sectionHeader || "") : ""
                }

                QQC2.ItemDelegate {
                    id: itemDelegate
                    anchors.fill: parent
                    visible: !delegateItem.isHeader
                    highlighted: !delegateItem.isHeader &&
                        (delegateItem.modelData.stationLink
                            ? root.stationPageActive
                            : root.currentSection === delegateItem.modelData.section &&
                              !root.stationPageActive)
                    padding: root.compactMode ? 6 : 10

                    contentItem: RowLayout {
                        spacing: root.compactMode ? 0 : 12

                        Kirigami.Icon {
                            Layout.preferredWidth: 22
                            Layout.preferredHeight: 22
                            Layout.alignment: root.compactMode ? Qt.AlignCenter : Qt.AlignVCenter
                            source: delegateItem.isHeader ? "" : (delegateItem.modelData.iconName || "")
                            isMask: true
                            color: itemDelegate.highlighted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                        }

                        QQC2.Label {
                            Layout.fillWidth: !root.compactMode
                            Layout.preferredWidth: root.compactMode ? 0 : -1
                            Layout.alignment: Qt.AlignVCenter
                            visible: !root.compactMode
                            text: (!root.compactMode && !delegateItem.isHeader) ? (delegateItem.modelData.title || "") : ""
                            color: itemDelegate.highlighted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                            elide: Text.ElideRight
                        }
                    }

                    QQC2.ToolTip.visible: root.compactMode && itemDelegate.hovered && !delegateItem.isHeader
                    QQC2.ToolTip.text: delegateItem.isHeader ? "" : (delegateItem.modelData.title || "")

                    onClicked: {
                        if (!delegateItem.isHeader) {
                            if (delegateItem.modelData.stationLink) {
                                root.stationOpenRequested()
                            } else {
                                root.sectionSelected(delegateItem.modelData.section)
                            }
                        }
                    }
                }
            }
        }
    }
}
