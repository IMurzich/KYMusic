import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

Item {
    id: fullRoot

    Layout.minimumWidth: 320
    Layout.preferredWidth: 360
    Layout.minimumHeight: 400
    Layout.preferredHeight: 440

    function formatTime(ms) {
        if (!ms || ms <= 0) return "0:00"
        let totalSeconds = Math.floor(ms / 1000)
        let mins = Math.floor(totalSeconds / 60)
        let secs = totalSeconds % 60
        return mins + ":" + (secs < 10 ? "0" : "") + secs
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        // Верхняя строка: лого KYMusic и кнопка открытия окна
        RowLayout {
            Layout.fillWidth: true

            Kirigami.Icon {
                source: "kymusic"
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
            }

            PlasmaComponents.Label {
                text: "KYMusic"
                font.weight: Font.Bold
                font.pixelSize: 13
                Layout.fillWidth: true
            }

            PlasmaComponents.ToolButton {
                icon.name: "window-new"
                text: "Открыть окно"
                display: PlasmaComponents.AbstractButton.IconOnly
                onClicked: root.openApp()
            }
        }

        // Обложка трека
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 160
            Layout.preferredHeight: 160
            radius: 12
            color: Kirigami.Theme.backgroundColor
            clip: true

            Image {
                anchors.fill: parent
                source: root.coverUrl.length > 0 ? root.coverUrl : ""
                fillMode: Image.PreserveAspectCrop
                smooth: true
            }

            Kirigami.Icon {
                anchors.centerIn: parent
                width: 64
                height: 64
                source: "kymusic"
                visible: root.coverUrl.length === 0
            }
        }

        // Название трека, артист и кнопка лайка
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    text: root.trackTitle
                    elide: Text.ElideRight
                    font.weight: Font.Bold
                    font.pixelSize: 15
                }

                PlasmaComponents.Label {
                    Layout.fillWidth: true
                    text: root.artist
                    elide: Text.ElideRight
                    opacity: 0.75
                    font.pixelSize: 12
                }
            }

            PlasmaComponents.ToolButton {
                icon.name: root.isLiked ? "emblem-favorite" : "love"
                display: PlasmaComponents.AbstractButton.IconOnly
                Layout.preferredWidth: 36
                Layout.preferredHeight: 36
                onClicked: root.toggleLike()
            }
        }

        // Прогресс-бар и таймкоды
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            PlasmaComponents.Slider {
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, root.durationMs)
                value: root.positionMs
                onMoved: root.seekPosition(value)
            }

            RowLayout {
                Layout.fillWidth: true

                PlasmaComponents.Label {
                    text: fullRoot.formatTime(root.positionMs)
                    opacity: 0.6
                    font.pixelSize: 10
                }

                Item { Layout.fillWidth: true }

                PlasmaComponents.Label {
                    text: fullRoot.formatTime(root.durationMs)
                    opacity: 0.6
                    font.pixelSize: 10
                }
            }
        }

        // Кнопки управления воспроизведением
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 16

            PlasmaComponents.ToolButton {
                icon.name: "media-skip-backward"
                Layout.preferredWidth: 38
                Layout.preferredHeight: 38
                onClicked: root.prevTrack()
            }

            PlasmaComponents.Button {
                icon.name: root.isPlaying ? "media-playback-pause" : "media-playback-start"
                Layout.preferredWidth: 46
                Layout.preferredHeight: 46
                onClicked: root.playPause()
            }

            PlasmaComponents.ToolButton {
                icon.name: "media-skip-forward"
                Layout.preferredWidth: 38
                Layout.preferredHeight: 38
                onClicked: root.nextTrack()
            }
        }

        // Громкость
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Kirigami.Icon {
                source: "audio-volume-medium"
                Layout.preferredWidth: 16
                Layout.preferredHeight: 16
            }

            PlasmaComponents.Slider {
                Layout.fillWidth: true
                from: 0.0
                to: 1.0
                value: root.volume
                onMoved: root.setAppVolume(value)
            }
        }

        // Секция «Моя волна»
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            PlasmaComponents.Button {
                icon.name: "media-playlist-shuffle"
                text: "Моя волна"
                Layout.fillWidth: true
                onClicked: root.startMyWave("default")
            }

            PlasmaComponents.ToolButton {
                icon.name: "overflow-menu"
                onClicked: waveModesMenu.open()

                PlasmaComponents.Menu {
                    id: waveModesMenu

                    PlasmaComponents.MenuItem {
                        text: "⚡ Бодрое"
                        onClicked: root.startMyWave("energetic")
                    }
                    PlasmaComponents.MenuItem {
                        text: "☕ Спокойное"
                        onClicked: root.startMyWave("calm")
                    }
                    PlasmaComponents.MenuItem {
                        text: "✨ Весёлое"
                        onClicked: root.startMyWave("happy")
                    }
                    PlasmaComponents.MenuItem {
                        text: "🌧️ Грустное"
                        onClicked: root.startMyWave("sad")
                    }
                    PlasmaComponents.MenuItem {
                        text: "❤️ Любимое"
                        onClicked: root.startMyWave("favorite")
                    }
                }
            }
        }
    }
}
