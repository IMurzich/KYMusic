import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import YaMusic 1.0

Item {
    id: root

    property var controller
    property string trackId: ""
    property string trackTitle: ""
    property string artist: ""
    property string artistId: ""
    property string album: ""
    property string albumId: ""
    property string coverUri: ""
    property int durationMs: 0
    property bool liked: false
    property bool disliked: false
    property bool showAdd: false

    signal addToPlaylistRequested()

    readonly property bool hasController:
        root.controller !== null && root.controller !== undefined

    readonly property bool hasTrack: root.trackId.length > 0
    readonly property bool isMobile:
        (typeof window !== "undefined" && window.isMobileMode)

    function popup(targetItem, x, y) {
        if (root.isMobile) {
            // Шторка создаётся при первом открытии: иначе Kirigami.OverlaySheet
            // строится в момент запуска, пока у окна ещё нет размеров, и его
            // implicitHeight зацикливается на собственном y.
            if (!mobileSheetLoader.active) {
                mobileSheetLoader.active = true
            }
            if (mobileSheetLoader.item) {
                mobileSheetLoader.item.open()
            }
        } else {
            if (targetItem) {
                desktopMenu.popup(targetItem, x !== undefined ? x : 0, y !== undefined ? y : targetItem.height)
            } else {
                desktopMenu.popup()
            }
        }
    }

    function show(targetItem, x, y) {
        popup(targetItem, x, y)
    }

    // =========================================================================
    // 1. Десктопное компактное меню KDE Breeze HIG
    // =========================================================================
    QQC2.Menu {
        id: desktopMenu
        padding: 4
        closePolicy: QQC2.Popup.CloseOnEscape | QQC2.Popup.CloseOnPressOutside

        component TrackMenuItem: QQC2.MenuItem {
            implicitWidth: 260
        }

        TrackMenuItem {
            text: qsTr("Моя волна по треку")
            icon.name: "network-wireless"
            enabled: root.hasTrack && root.hasController && root.controller.stationsController !== undefined
            onTriggered: {
                if (root.hasController && root.controller.stationsController) {
                    root.controller.stationsController.startTrackWave(root.trackId, root.trackTitle)
                }
            }
        }

        TrackMenuItem {
            text: root.liked ? qsTr("Убрать из «Мне нравится»") : qsTr("Мне нравится")
            icon.name: root.liked ? "starred-symbolic" : "non-starred-symbolic"
            enabled: root.hasTrack && root.hasController
            onTriggered: {
                if (root.hasController) {
                    root.controller.toggleLike(root.trackId, root.liked)
                }
            }
        }

        TrackMenuItem {
            text: root.disliked ? qsTr("Убрать дизлайк") : qsTr("Не нравится")
            icon.name: "dialog-cancel"
            enabled: root.hasTrack && root.hasController
            onTriggered: {
                if (root.hasController) {
                    root.controller.toggleDislike(root.trackId, root.disliked)
                }
            }
        }

        QQC2.MenuSeparator {}

        TrackMenuItem {
            text: qsTr("Добавить следующим в очередь")
            icon.name: "list-add"
            enabled: root.hasTrack && root.hasController
            onTriggered: {
                if (root.hasController) {
                    root.controller.addTrackNextInQueue(root.trackId, root.trackTitle, root.artist, root.album, root.coverUri, root.durationMs)
                }
            }
        }

        TrackMenuItem {
            text: qsTr("Добавить в плейлист")
            icon.name: "folder-add"
            visible: root.showAdd
            enabled: root.hasTrack && root.hasController
            onTriggered: root.addToPlaylistRequested()
        }

        TrackMenuItem {
            text: qsTr("Скачать")
            icon.name: "download"
            enabled: root.hasTrack && root.hasController
            onTriggered: {
                if (root.hasController) {
                    root.controller.downloadTrack(
                        root.trackId, root.trackTitle, root.artist, root.album, root.coverUri, root.durationMs
                    )
                }
            }
        }

        QQC2.MenuSeparator {}

        TrackMenuItem {
            text: qsTr("Перейти к исполнителю")
            icon.name: "view-media-artist"
            enabled: root.artistId.length > 0 && root.hasController
            onTriggered: {
                if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
                    window.activeOverlay = window.overlayNone
                }
                if (root.hasController) {
                    root.controller.loadArtist(root.artistId)
                }
            }
        }

        TrackMenuItem {
            text: qsTr("Перейти к альбому")
            icon.name: "media-optical-audio"
            enabled: root.albumId.length > 0 && root.hasController
            onTriggered: {
                if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
                    window.activeOverlay = window.overlayNone
                }
                if (root.hasController) {
                    root.controller.loadAlbum(root.albumId)
                }
            }
        }

        TrackMenuItem {
            text: qsTr("Скопировать «Исполнитель — Название»")
            icon.name: "edit-copy"
            enabled: root.hasController
            onTriggered: {
                if (root.hasController) {
                    root.controller.copyTrack(root.trackTitle, root.artist)
                }
            }
        }
    }

    // =========================================================================
    // 2. Мобильная нативная нижняя шторка Kirigami.OverlaySheet для Plasma Mobile
    // =========================================================================
    Loader {
        id: mobileSheetLoader
        active: false

        sourceComponent: Component {
            Kirigami.OverlaySheet {
                id: mobileSheet
                parent: (typeof window !== "undefined" && window.overlay) ? window.overlay : root

                header: RowLayout {
                    spacing: 12
                    Layout.fillWidth: true

                    Rectangle {
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        radius: 6
                        clip: true
                        color: Kirigami.Theme.backgroundColor

                        Image {
                            anchors.fill: parent
                            source: root.coverUri.length > 0 ? ("image://yandex/" + root.coverUri) : ""
                            fillMode: Image.PreserveAspectCrop
                        }

                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: 24
                            height: 24
                            source: "kymusic"
                            visible: root.coverUri.length === 0
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Kirigami.Heading {
                            Layout.fillWidth: true
                            level: 3
                            text: root.trackTitle.length > 0 ? root.trackTitle : qsTr("Без названия")
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }

                        QQC2.Label {
                            Layout.fillWidth: true
                            text: root.artist
                            font.pixelSize: 12
                            color: Kirigami.Theme.disabledTextColor
                            elide: Text.ElideRight
                            maximumLineCount: 1
                        }
                    }
                }

                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true

                    component SheetItem: QQC2.ItemDelegate {
                        id: sItem
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46

                        contentItem: RowLayout {
                            spacing: 12

                            Kirigami.Icon {
                                source: sItem.icon.name
                                Layout.preferredWidth: 22
                                Layout.preferredHeight: 22
                            }

                            QQC2.Label {
                                Layout.fillWidth: true
                                text: sItem.text
                                font.pixelSize: 14
                                elide: Text.ElideRight
                            }
                        }
                    }

                    SheetItem {
                        text: qsTr("Моя волна по треку")
                        icon.name: "network-wireless"
                        enabled: root.hasTrack && root.hasController && root.controller.stationsController !== undefined
                        onClicked: {
                            mobileSheet.close()
                            if (root.hasController && root.controller.stationsController) {
                                root.controller.stationsController.startTrackWave(root.trackId, root.trackTitle)
                            }
                        }
                    }

                    SheetItem {
                        text: root.liked ? qsTr("Убрать из «Мне нравится»") : qsTr("Мне нравится")
                        icon.name: root.liked ? "starred-symbolic" : "non-starred-symbolic"
                        enabled: root.hasTrack && root.hasController
                        onClicked: {
                            mobileSheet.close()
                            if (root.hasController) {
                                root.controller.toggleLike(root.trackId, root.liked)
                            }
                        }
                    }

                    SheetItem {
                        text: root.disliked ? qsTr("Убрать дизлайк") : qsTr("Не нравится")
                        icon.name: "dialog-cancel"
                        enabled: root.hasTrack && root.hasController
                        onClicked: {
                            mobileSheet.close()
                            if (root.hasController) {
                                root.controller.toggleDislike(root.trackId, root.disliked)
                            }
                        }
                    }

                    SheetItem {
                        text: qsTr("Добавить следующим в очередь")
                        icon.name: "list-add"
                        enabled: root.hasTrack && root.hasController
                        onClicked: {
                            mobileSheet.close()
                            if (root.hasController) {
                                root.controller.addTrackNextInQueue(root.trackId, root.trackTitle, root.artist, root.album, root.coverUri, root.durationMs)
                            }
                        }
                    }

                    SheetItem {
                        text: qsTr("Добавить в плейлист")
                        icon.name: "folder-add"
                        visible: root.showAdd
                        enabled: root.hasTrack && root.hasController
                        onClicked: {
                            mobileSheet.close()
                            root.addToPlaylistRequested()
                        }
                    }

                    SheetItem {
                        text: qsTr("Скачать трек")
                        icon.name: "download"
                        enabled: root.hasTrack && root.hasController
                        onClicked: {
                            mobileSheet.close()
                            if (root.hasController) {
                                root.controller.downloadTrack(
                                    root.trackId, root.trackTitle, root.artist, root.album, root.coverUri, root.durationMs
                                )
                            }
                        }
                    }

                    SheetItem {
                        text: qsTr("Перейти к исполнителю")
                        icon.name: "view-media-artist"
                        enabled: root.artistId.length > 0 && root.hasController
                        onClicked: {
                            mobileSheet.close()
                            if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
                                window.activeOverlay = window.overlayNone
                            }
                            if (root.hasController) {
                                root.controller.loadArtist(root.artistId)
                            }
                        }
                    }

                    SheetItem {
                        text: qsTr("Перейти к альбому")
                        icon.name: "media-optical-audio"
                        enabled: root.albumId.length > 0 && root.hasController
                        onClicked: {
                            mobileSheet.close()
                            if (typeof window !== "undefined" && window.activeOverlay === window.overlayLyrics) {
                                window.activeOverlay = window.overlayNone
                            }
                            if (root.hasController) {
                                root.controller.loadAlbum(root.albumId)
                            }
                        }
                    }

                    SheetItem {
                        text: qsTr("Скопировать название")
                        icon.name: "edit-copy"
                        enabled: root.hasController
                        onClicked: {
                            mobileSheet.close()
                            if (root.hasController) {
                                root.controller.copyTrack(root.trackTitle, root.artist)
                            }
                        }
                    }
                }
            }
        }
    }
}
