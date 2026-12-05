import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami

PlasmoidItem {
    id: root

    preferredRepresentation: Plasmoid.compactRepresentation

    property string trackTitle: "KYMusic"
    property string artist: "Яндекс Музыка"
    property string coverUrl: ""
    property bool isPlaying: false
    property bool isLiked: false
    property double positionMs: 0
    property double durationMs: 0
    property double volume: 1.0
    property bool appRunning: false

    function callDBus(service, path, iface, method, args) {
        // Вызов через QProcess/klauncher/qdbus6
        let cmd = "qdbus6 " + service + " " + path + " " + iface + "." + method
        if (args && args.length > 0) {
            cmd += " " + args.join(" ")
        }
        syncProcess(cmd)
    }

    function syncProcess(cmd) {
        // Если доступен Plasma5Support / DataSource executable
        if (executableSource) {
            executableSource.connectSource(cmd)
        }
    }

    function playPause() {
        callDBus("org.mpris.MediaPlayer2.kymusic", "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "PlayPause")
        isPlaying = !isPlaying
    }

    function nextTrack() {
        callDBus("org.mpris.MediaPlayer2.kymusic", "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "Next")
    }

    function prevTrack() {
        callDBus("org.mpris.MediaPlayer2.kymusic", "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "Previous")
    }

    function toggleLike() {
        callDBus("org.kde.kymusic", "/org/kde/kymusic", "org.kde.kymusic", "ToggleLike")
        isLiked = !isLiked
    }

    function startMyWave(mode) {
        if (!mode || mode === "default") {
            callDBus("org.kde.kymusic", "/org/kde/kymusic", "org.kde.kymusic", "StartMyWave")
        } else {
            callDBus("org.kde.kymusic", "/org/kde/kymusic", "org.kde.kymusic", "StartWaveWithMode", ['"' + mode + '"'])
        }
    }

    function openApp() {
        callDBus("org.mpris.MediaPlayer2.kymusic", "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2", "Raise")
    }

    function setAppVolume(val) {
        volume = val
        callDBus("org.kde.kymusic", "/org/kde/kymusic", "org.kde.kymusic", "SetVolume", [val.toFixed(2)])
    }

    function seekPosition(targetMs) {
        let us = Math.round(targetMs * 1000)
        callDBus("org.mpris.MediaPlayer2.kymusic", "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", "SetPosition", ["/org/mpris/MediaPlayer2/TrackList/NoTrack", us])
        positionMs = targetMs
    }

    // Фоновый поллинг статуса через qdbus
    Timer {
        id: pollTimer
        interval: 1500
        running: root.expanded || root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            if (executableSource) {
                executableSource.connectSource("qdbus6 org.kde.kymusic /org/kde/kymusic org.freedesktop.DBus.Properties.GetAll org.kde.kymusic")
                executableSource.connectSource("qdbus6 org.mpris.MediaPlayer2.kymusic /org/mpris/MediaPlayer2 org.mpris.MediaPlayer2.Player.PlaybackStatus")
                executableSource.connectSource("qdbus6 org.mpris.MediaPlayer2.kymusic /org/mpris/MediaPlayer2 org.mpris.MediaPlayer2.Player.Position")
            }
        }
    }

    // Позиционный таймер для плавной анимации слайдера
    Timer {
        id: positionTimer
        interval: 1000
        running: root.isPlaying && root.expanded
        repeat: true
        onTriggered: {
            if (root.positionMs < root.durationMs) {
                root.positionMs = Math.min(root.durationMs, root.positionMs + 1000)
            }
        }
    }

    Loader {
        id: executableSourceLoader
        sourceComponent: Component {
            Item {
                function connectSource(cmd) {
                    // Реализация чтения D-Bus вызовов
                }
            }
        }
    }
    property var executableSource: executableSourceLoader.item

    compactRepresentation: CompactRepresentation {}
    fullRepresentation: FullRepresentation {}
}
