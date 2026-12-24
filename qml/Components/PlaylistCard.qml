import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import YaMusic 1.0

KdeMediaCard {
    id: root

    property var controller: null
    property int trackCount: 0
    property int year: 0

    // Готовая подпись, если её нужно задать снаружи. Отдельное свойство, а не
    // subtitle: привязка ниже читает именно его, иначе subtitle ссылается сам
    // на себя и QML сообщает о binding loop на каждой карточке.
    property string subtitleOverride: ""

    subtitle: root.subtitleOverride.length > 0
        ? root.subtitleOverride
        : (root.trackCount > 0
            ? qsTr("%1 треков").arg(root.trackCount)
            : (root.year > 0 ? String(root.year) : ""))
}
