#include "KYMusicDBusService.h"

#include "../Core/AppController.h"
#include "../Core/StationsController.h"

#include <QDBusConnection>
#include <QDBusMessage>

namespace {
constexpr auto kKYMusicServiceName = "org.kde.kymusic";
constexpr auto kKYMusicObjectPath = "/org/kde/kymusic";
constexpr auto kKYMusicInterface = "org.kde.kymusic";
} // namespace

KYMusicDBusAdaptor::KYMusicDBusAdaptor(AppController *parent)
    : QDBusAbstractAdaptor(parent), m_appController(parent) {}

bool KYMusicDBusAdaptor::isLiked() const {
  return m_appController ? m_appController->currentTrackLiked() : false;
}

bool KYMusicDBusAdaptor::isDisliked() const {
  if (!m_appController) return false;
  const QString id = m_appController->currentTrackId();
  return id.isEmpty() ? false : m_appController->isTrackDisliked(id);
}

double KYMusicDBusAdaptor::volume() const {
  return m_appController ? static_cast<double>(m_appController->volume()) : 1.0;
}

void KYMusicDBusAdaptor::setVolume(double vol) {
  if (m_appController) {
    m_appController->setVolume(static_cast<float>(qBound(0.0, vol, 1.0)));
  }
}

QString KYMusicDBusAdaptor::trackId() const {
  return m_appController ? m_appController->currentTrackId() : QString();
}

QString KYMusicDBusAdaptor::trackTitle() const {
  return m_appController ? m_appController->currentTrackTitle() : QString();
}

QString KYMusicDBusAdaptor::artist() const {
  return m_appController ? m_appController->currentTrackArtist() : QString();
}

QString KYMusicDBusAdaptor::album() const {
  return m_appController ? m_appController->currentAlbumTitle() : QString();
}

QString KYMusicDBusAdaptor::coverUri() const {
  return m_appController ? m_appController->currentTrackCoverUri() : QString();
}

bool KYMusicDBusAdaptor::isPlaying() const {
  return m_appController ? m_appController->isPlaying() : false;
}

void KYMusicDBusAdaptor::ToggleLike() {
  if (!m_appController) return;
  const QString id = m_appController->currentTrackId();
  if (!id.isEmpty()) {
    m_appController->toggleLike(id, !m_appController->currentTrackLiked());
  }
}

void KYMusicDBusAdaptor::ToggleDislike() {
  if (!m_appController) return;
  const QString id = m_appController->currentTrackId();
  if (!id.isEmpty()) {
    const bool disliked = m_appController->isTrackDisliked(id);
    m_appController->toggleDislike(id, !disliked);
  }
}

void KYMusicDBusAdaptor::StartMyWave() {
  if (m_appController) {
    m_appController->ensureMyWaveLoaded();
  }
}

void KYMusicDBusAdaptor::StartWaveWithMode(const QString &mode) {
  if (!m_appController || !m_appController->stationsController()) return;

  const QString m = mode.trimmed().toLower();
  if (m == QStringLiteral("energetic") || m == QStringLiteral("energy") || m == QStringLiteral("бодрое")) {
    m_appController->stationsController()->playStation(QStringLiteral("mood"), QStringLiteral("energetic"), QStringLiteral("Бодрое"));
  } else if (m == QStringLiteral("calm") || m == QStringLiteral("спокойное")) {
    m_appController->stationsController()->playStation(QStringLiteral("mood"), QStringLiteral("calm"), QStringLiteral("Спокойное"));
  } else if (m == QStringLiteral("happy") || m == QStringLiteral("веселое") || m == QStringLiteral("весёлое")) {
    m_appController->stationsController()->playStation(QStringLiteral("mood"), QStringLiteral("happy"), QStringLiteral("Весёлое"));
  } else if (m == QStringLiteral("sad") || m == QStringLiteral("грустное")) {
    m_appController->stationsController()->playStation(QStringLiteral("mood"), QStringLiteral("sad"), QStringLiteral("Грустное"));
  } else if (m == QStringLiteral("favorite") || m == QStringLiteral("любимое")) {
    m_appController->stationsController()->playStation(QStringLiteral("diversity"), QStringLiteral("favorite"), QStringLiteral("Любимое"));
  } else if (m == QStringLiteral("discover") || m == QStringLiteral("незнакомое")) {
    m_appController->stationsController()->playStation(QStringLiteral("diversity"), QStringLiteral("discover"), QStringLiteral("Незнакомое"));
  } else if (m == QStringLiteral("popular") || m == QStringLiteral("популярное")) {
    m_appController->stationsController()->playStation(QStringLiteral("diversity"), QStringLiteral("popular"), QStringLiteral("Популярное"));
  } else {
    m_appController->ensureMyWaveLoaded();
  }
}

void KYMusicDBusAdaptor::ToggleMiniPlayer() {
  if (m_appController) {
    m_appController->requestToggleMiniPlayer();
  }
}

void KYMusicDBusAdaptor::ShowMainWindow() {
  if (m_appController) {
    m_appController->requestShowMainWindow();
  }
}

KYMusicDBusService::KYMusicDBusService(AppController *appController, QObject *parent)
    : QObject(parent), m_appController(appController) {
  Q_ASSERT(m_appController != nullptr);
  m_adaptor = new KYMusicDBusAdaptor(m_appController);

  connect(m_appController, &AppController::currentTrackChanged, this,
          &KYMusicDBusService::onCurrentTrackChanged);
  connect(m_appController, &AppController::playingChanged, this,
          &KYMusicDBusService::onPlayingChanged);
  connect(m_appController, &AppController::volumeChanged, this,
          &KYMusicDBusService::onVolumeChanged);

  registerService();
}

KYMusicDBusService::~KYMusicDBusService() {
  unregisterService();
}

bool KYMusicDBusService::registerService() {
  if (m_registered) return true;

  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.registerService(QString::fromLatin1(kKYMusicServiceName))) {
    // Уже зарегистрирован или не удалось
  }

  if (!bus.registerObject(QString::fromLatin1(kKYMusicObjectPath), m_appController,
                          QDBusConnection::ExportAdaptors)) {
    return false;
  }

  m_registered = true;
  return true;
}

void KYMusicDBusService::unregisterService() {
  if (!m_registered) return;
  QDBusConnection bus = QDBusConnection::sessionBus();
  bus.unregisterObject(QString::fromLatin1(kKYMusicObjectPath));
  bus.unregisterService(QString::fromLatin1(kKYMusicServiceName));
  m_registered = false;
}

void KYMusicDBusService::onCurrentTrackChanged() {
  if (!m_adaptor) return;
  emit m_adaptor->trackChanged();
  emit m_adaptor->likedChanged(m_adaptor->isLiked());
  emit m_adaptor->dislikedChanged(m_adaptor->isDisliked());

  QVariantMap changed;
  changed.insert(QStringLiteral("TrackId"), m_adaptor->trackId());
  changed.insert(QStringLiteral("TrackTitle"), m_adaptor->trackTitle());
  changed.insert(QStringLiteral("Artist"), m_adaptor->artist());
  changed.insert(QStringLiteral("Album"), m_adaptor->album());
  changed.insert(QStringLiteral("CoverUri"), m_adaptor->coverUri());
  changed.insert(QStringLiteral("Liked"), m_adaptor->isLiked());
  changed.insert(QStringLiteral("Disliked"), m_adaptor->isDisliked());

  QDBusMessage msg = QDBusMessage::createSignal(
      QString::fromLatin1(kKYMusicObjectPath),
      QStringLiteral("org.freedesktop.DBus.Properties"),
      QStringLiteral("PropertiesChanged"));
  msg << QString::fromLatin1(kKYMusicInterface) << changed << QStringList();
  QDBusConnection::sessionBus().send(msg);
}

void KYMusicDBusService::onPlayingChanged() {
  if (!m_adaptor) return;
  const bool p = m_adaptor->isPlaying();
  emit m_adaptor->playbackChanged(p);

  QVariantMap changed;
  changed.insert(QStringLiteral("Playing"), p);

  QDBusMessage msg = QDBusMessage::createSignal(
      QString::fromLatin1(kKYMusicObjectPath),
      QStringLiteral("org.freedesktop.DBus.Properties"),
      QStringLiteral("PropertiesChanged"));
  msg << QString::fromLatin1(kKYMusicInterface) << changed << QStringList();
  QDBusConnection::sessionBus().send(msg);
}

void KYMusicDBusService::onVolumeChanged() {
  if (!m_adaptor) return;
  const double v = m_adaptor->volume();
  emit m_adaptor->volumeChanged(v);

  QVariantMap changed;
  changed.insert(QStringLiteral("Volume"), v);

  QDBusMessage msg = QDBusMessage::createSignal(
      QString::fromLatin1(kKYMusicObjectPath),
      QStringLiteral("org.freedesktop.DBus.Properties"),
      QStringLiteral("PropertiesChanged"));
  msg << QString::fromLatin1(kKYMusicInterface) << changed << QStringList();
  QDBusConnection::sessionBus().send(msg);
}
