import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

Item {
    id: compactRoot

    readonly property bool inVerticalPanel:
        Plasmoid.formFactor === PlasmaCore.Types.Vertical

    Layout.minimumWidth: inVerticalPanel ? Plasmoid.configuration.iconSize : (buttonsRow.width + labelItem.width + 48)
    Layout.preferredWidth: inVerticalPanel ? Plasmoid.configuration.iconSize : 220
    Layout.minimumHeight: inVerticalPanel ? 140 : Plasmoid.configuration.iconSize
    Layout.preferredHeight: Plasmoid.configuration.iconSize

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        onClicked: (mouse) => {
            if (mouse.button === Qt.MiddleButton) {
                root.playPause()
            } else {
                root.expanded = !root.expanded
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 6
        visible: !inVerticalPanel

        // Мини-обложка трека
        Rectangle {
            Layout.preferredWidth: Math.min(parent.height - 4, 36)
            Layout.preferredHeight: Layout.preferredWidth
            Layout.alignment: Qt.AlignVCenter
            radius: 4
            color: Kirigami.Theme.backgroundColor
            clip: true

            Image {
                anchors.fill: parent
                source: root.coverUrl.length > 0 ? root.coverUrl : "kymusic"
                fillMode: Image.PreserveAspectCrop
                smooth: true
            }

            Kirigami.Icon {
                anchors.centerIn: parent
                width: 20
                height: 20
                source: "kymusic"
                visible: root.coverUrl.length === 0
            }
        }

        // Текст трека и артиста
        Item {
            id: labelItem
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: 1

                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    text: root.trackTitle
                    elide: Text.ElideRight
                    font.weight: Font.DemiBold
                    font.pixelSize: 11
                }

                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    text: root.artist
                    elide: Text.ElideRight
                    opacity: 0.75
                    font.pixelSize: 9
                }
            }
        }

        // Кнопки быстрого управления
        RowLayout {
            id: buttonsRow
            spacing: 2
            Layout.alignment: Qt.AlignVCenter

            PlasmaComponents.ToolButton {
                icon.name: "media-skip-backward"
                display: PlasmaComponents.AbstractButton.IconOnly
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                onClicked: root.prevTrack()
            }

            PlasmaComponents.ToolButton {
                icon.name: root.isPlaying ? "media-playback-pause" : "media-playback-start"
                display: PlasmaComponents.AbstractButton.IconOnly
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                onClicked: root.playPause()
            }

            PlasmaComponents.ToolButton {
                icon.name: "media-skip-forward"
                display: PlasmaComponents.AbstractButton.IconOnly
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                onClicked: root.nextTrack()
            }
        }
    }

    // Вертикальная панель
    ColumnLayout {
        anchors.fill: parent
        spacing: 4
        visible: inVerticalPanel

        Kirigami.Icon {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: parent.width - 6
            Layout.preferredHeight: Layout.preferredWidth
            source: root.coverUrl.length > 0 ? root.coverUrl : "kymusic"
        }

        PlasmaComponents.ToolButton {
            Layout.alignment: Qt.AlignHCenter
            icon.name: root.isPlaying ? "media-playback-pause" : "media-playback-start"
            onClicked: root.playPause()
        }
    }
}
