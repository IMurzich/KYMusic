import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import YaMusic 1.0
import "../Components"

Item {
    id: root

    property var controller: null
    property int currentTab: 0 // 0 = Обзор, 1 = Поиск, 2 = Мои подписки

    readonly property var landingPodcasts:
        root.controller !== null && root.controller !== undefined
            ? root.controller.podcasts
            : []

    readonly property var searchPodcasts:
        root.controller && root.controller.searchController
            ? root.controller.searchController.podcasts
            : []

    readonly property var subscribedPodcasts:
        root.controller && root.controller.audiobookPodcastService
            ? root.controller.audiobookPodcastService.subscribedPodcasts
            : []

    readonly property var currentModel: {
        if (currentTab === 2) return subscribedPodcasts
        if (currentTab === 1) return searchPodcasts
        // На вкладке «Обзор» показываем подкасты лендинга + найденные, если есть
        if (landingPodcasts.length > 0) return landingPodcasts
        return searchPodcasts
    }

    readonly property bool isMobile: (typeof window !== "undefined" && window.isMobileMode) || width < 600
    readonly property int horizontalPadding: isMobile ? 12 : 24
    readonly property int gridSpacing: isMobile ? 10 : 16
    readonly property int columns: isMobile
        ? 2
        : Math.max(2, Math.floor((width - horizontalPadding * 2 + gridSpacing) / (184 + gridSpacing)))
    readonly property int cardWidth: Math.max(120, Math.floor((width - horizontalPadding * 2 - (columns - 1) * gridSpacing) / columns))
    readonly property int cardHeight: cardWidth + 62

    width: parent ? parent.width : 0
    implicitWidth: width
    implicitHeight: contentColumn.implicitHeight + horizontalPadding * 2
    height: implicitHeight

    Rectangle {
        anchors.fill: parent
        color: AppTheme.backgroundPrimary
    }

    ColumnLayout {
        id: contentColumn
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: root.horizontalPadding
        spacing: Kirigami.Units.largeSpacing

        // Заголовок
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Heading {
                Layout.fillWidth: true
                level: 1
                font.bold: true
                text: qsTr("Подкасты")
            }

            QQC2.ToolButton {
                visible: (typeof window !== "undefined" && window.isMobileMode)
                icon.name: "application-menu"
                onClicked: {
                    if (typeof mainLayout !== "undefined") {
                        mainLayout.openMenu(this)
                    }
                }
            }
        }

        // Поисковая строка подкастов
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Kirigami.SearchField {
                id: podcastSearchField
                Layout.fillWidth: true
                placeholderText: qsTr("Поиск подкастов по названию или теме…")
                onAccepted: {
                    const q = text.trim()
                    if (q.length > 0 && root.controller) {
                        root.currentTab = 1
                        root.controller.search(q)
                    }
                }
            }

            QQC2.Button {
                text: qsTr("Найти")
                icon.name: "edit-find"
                enabled: podcastSearchField.text.trim().length > 0
                onClicked: {
                    const q = podcastSearchField.text.trim()
                    if (q.length > 0 && root.controller) {
                        root.currentTab = 1
                        root.controller.search(q)
                    }
                }
            }
        }

        // Быстрые темы для открытия новых подкастов
        Flow {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Repeater {
                model: [
                    qsTr("Технологии"),
                    qsTr("Наука"),
                    qsTr("История"),
                    qsTr("Комедия"),
                    qsTr("Кино"),
                    qsTr("Психология"),
                    qsTr("Музыка")
                ]
                delegate: QQC2.Button {
                    required property string modelData
                    text: modelData
                    flat: true
                    highlighted: podcastSearchField.text.trim() === modelData && root.currentTab === 1
                    onClicked: {
                        podcastSearchField.text = modelData
                        if (root.controller) {
                            root.currentTab = 1
                            root.controller.search(modelData)
                        }
                    }
                }
            }
        }

        // Вкладки в стиле KDE
        Flow {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC2.Button {
                text: qsTr("Подборка") + (root.landingPodcasts.length > 0 ? (" (" + root.landingPodcasts.length + ")") : "")
                icon.name: "podcast-amarok"
                checkable: true
                checked: root.currentTab === 0
                highlighted: root.currentTab === 0
                onClicked: root.currentTab = 0
            }

            QQC2.Button {
                text: qsTr("Результаты поиска") + (root.searchPodcasts.length > 0 ? (" (" + root.searchPodcasts.length + ")") : "")
                icon.name: "edit-find"
                checkable: true
                checked: root.currentTab === 1
                highlighted: root.currentTab === 1
                onClicked: root.currentTab = 1
            }

            QQC2.Button {
                text: qsTr("Мои подписки") + (root.subscribedPodcasts.length > 0 ? (" (" + root.subscribedPodcasts.length + ")") : "")
                icon.name: "starred-symbolic"
                checkable: true
                checked: root.currentTab === 2
                highlighted: root.currentTab === 2
                onClicked: root.currentTab = 2
            }
        }

        // Заглушка, если список пуст
        Kirigami.PlaceholderMessage {
            Layout.fillWidth: true
            Layout.preferredHeight: 220
            visible: root.currentModel.length === 0
            icon.name: root.currentTab === 2 ? "starred-symbolic" : (root.currentTab === 1 ? "edit-find" : "podcast-amarok")
            text: root.currentTab === 2
                ? qsTr("У вас пока нет подписок на подкасты")
                : (root.currentTab === 1
                    ? qsTr("Подкасты не найдены")
                    : qsTr("Подкасты пока не загрузились"))
            explanation: root.currentTab === 2
                ? qsTr("Нажмите звёздочку на карточке любого подкаста, чтобы подписаться.")
                : (root.currentTab === 1
                    ? qsTr("Введите запрос или выберите одну из тем выше.")
                    : qsTr("Выберите тему выше или проверьте подключение к интернету."))
        }

        // Сетка карточек без наложений (фиксированный cardWidth и cardHeight)
        Grid {
            Layout.fillWidth: true
            columns: root.columns
            rowSpacing: root.gridSpacing
            columnSpacing: root.gridSpacing
            visible: root.currentModel.length > 0

            Repeater {
                model: root.currentModel

                delegate: Item {
                    required property var modelData
                    width: root.cardWidth
                    height: root.cardHeight

                    KdeMediaCard {
                        id: mediaCard
                        width: root.cardWidth
                        height: root.cardHeight
                        cardWidth: root.cardWidth
                        cardHeight: root.cardHeight
                        title: String(modelData.title || "")
                        subtitle: String(modelData.description || "")
                        coverUri: String(modelData.coverUri || "")

                        onActivated: {
                            if (root.controller && modelData.id) {
                                root.controller.loadAlbum(String(modelData.id))
                            }
                        }
                        onPlayRequested: {
                            if (root.controller && modelData.id) {
                                root.controller.playAlbum(String(modelData.id))
                            }
                        }
                    }

                    // Кнопка подписки (звёздочка в верхнем правом углу)
                    QQC2.RoundButton {
                        anchors.top: parent.top
                        anchors.right: parent.right
                        anchors.margins: 10
                        width: 30
                        height: 30
                        z: 10
                        readonly property bool isSubscribed: root.controller && root.controller.audiobookPodcastService &&
                                                             root.controller.audiobookPodcastService.isSubscribed(String(modelData.id || ""))
                        icon.name: isSubscribed ? "starred-symbolic" : "non-starred-symbolic"
                        icon.width: 16
                        icon.height: 16
                        opacity: 0.92
                        QQC2.ToolTip.visible: hovered
                        QQC2.ToolTip.text: isSubscribed ? qsTr("Отписаться от подкаста") : qsTr("Подписаться на подкаст")
                        onClicked: {
                            if (root.controller && root.controller.audiobookPodcastService && modelData.id) {
                                root.controller.audiobookPodcastService.toggleSubscription(
                                    String(modelData.id),
                                    String(modelData.title || ""),
                                    String(modelData.coverUri || "")
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}
