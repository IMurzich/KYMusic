#include "AudiobookPodcastService.h"
#include "../Playback/PlaybackController.h"
#include "../Player/PlayerService.h"

#include "AppConfig.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>

#if defined(HAVE_KF6_NOTIFICATIONS) && !defined(Q_OS_ANDROID)
#include <KNotification>
#endif

AudiobookPodcastService::AudiobookPodcastService(PlaybackController *playbackController,
                                                 PlayerService *playerService,
                                                 QObject *parent)
    : QObject(parent),
      m_playbackController(playbackController),
      m_playerService(playerService) {
  loadSettings();

  if (m_playerService) {
    connect(m_playerService, &PlayerService::positionChanged, this,
            &AudiobookPodcastService::onPositionChanged);
    connect(m_playerService, &PlayerService::playbackRateChanged, this,
            &AudiobookPodcastService::playbackRateChanged);
  }

  if (m_playbackController) {
    connect(m_playbackController, &PlaybackController::currentTrackChanged, this,
            &AudiobookPodcastService::onCurrentTrackChanged);
  }
}

AudiobookPodcastService::~AudiobookPodcastService() {
  saveSettings();
}

qreal AudiobookPodcastService::playbackRate() const {
  return m_playerService ? m_playerService->playbackRate() : 1.0;
}

void AudiobookPodcastService::setPlaybackRate(qreal rate) {
  if (m_playerService) {
    m_playerService->setPlaybackRate(rate);
  }
}

qint64 AudiobookPodcastService::savedPosition(const QString &trackId) const {
  if (trackId.isEmpty()) return 0;
  return m_trackPositions.value(trackId).toVariant().toLongLong();
}

void AudiobookPodcastService::savePosition(const QString &albumId, const QString &trackId,
                                          qint64 positionMs) {
  if (trackId.isEmpty() || positionMs < 0) return;

  m_trackPositions[trackId] = positionMs;
  if (!albumId.isEmpty()) {
    m_albumChapters[albumId] = trackId;
  }
  saveSettings();
  emit progressUpdated(trackId, positionMs);
}

QString AudiobookPodcastService::lastPlayedChapter(const QString &albumId) const {
  if (albumId.isEmpty()) return {};
  return m_albumChapters.value(albumId).toString();
}

double AudiobookPodcastService::chapterProgress(const QString &trackId, qint64 durationMs) const {
  if (durationMs <= 0) return 0.0;
  const qint64 pos = savedPosition(trackId);
  return qBound(0.0, static_cast<double>(pos) / static_cast<double>(durationMs), 1.0);
}

void AudiobookPodcastService::resetProgress(const QString &albumId) {
  if (albumId.isEmpty()) return;
  m_albumChapters.remove(albumId);
  saveSettings();
}

bool AudiobookPodcastService::isSubscribed(const QString &podcastId) const {
  if (podcastId.isEmpty()) return false;
  return m_subscriptions.contains(podcastId);
}

void AudiobookPodcastService::toggleSubscription(const QString &podcastId, const QString &title,
                                                const QString &coverUri) {
  if (isSubscribed(podcastId)) {
    unsubscribe(podcastId);
  } else {
    subscribe(podcastId, title, coverUri);
  }
}

void AudiobookPodcastService::subscribe(const QString &podcastId, const QString &title,
                                       const QString &coverUri) {
  if (podcastId.isEmpty()) return;

  QJsonObject obj;
  obj[QStringLiteral("id")] = podcastId;
  obj[QStringLiteral("title")] = title;
  obj[QStringLiteral("coverUri")] = coverUri;
  obj[QStringLiteral("subscribedAt")] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

  m_subscriptions[podcastId] = obj;
  saveSettings();
  emit subscriptionsChanged();

  notifyNewEpisode(title, tr("Вы успешно подписались на подкаст"));
}

void AudiobookPodcastService::unsubscribe(const QString &podcastId) {
  if (podcastId.isEmpty()) return;
  m_subscriptions.remove(podcastId);
  saveSettings();
  emit subscriptionsChanged();
}

QVariantList AudiobookPodcastService::subscribedPodcastsList() const {
  QVariantList list;
  for (auto it = m_subscriptions.begin(); it != m_subscriptions.end(); ++it) {
    list.append(it.value().toObject().toVariantMap());
  }
  return list;
}

void AudiobookPodcastService::notifyNewEpisode(const QString &podcastTitle,
                                              const QString &episodeTitle) {
  emit notificationTriggered(podcastTitle, episodeTitle);

#if defined(HAVE_KF6_NOTIFICATIONS) && !defined(Q_OS_ANDROID)
  KNotification *notif = new KNotification(QStringLiteral("notification"),
                                           KNotification::CloseOnTimeout);
  notif->setTitle(podcastTitle);
  notif->setText(episodeTitle);
  notif->setIconName(QStringLiteral("podcast-amarok"));
  notif->sendEvent();
#endif
}

void AudiobookPodcastService::onPositionChanged(qint64 position) {
  if (m_currentTrackId.isEmpty() || position <= 0) return;

  // Сохраняем позицию каждые 5 секунд, чтобы не спамить в настройки
  if (qAbs(position - m_lastSavedPosition) >= 5000) {
    m_lastSavedPosition = position;
    m_trackPositions[m_currentTrackId] = position;
    if (!m_currentAlbumId.isEmpty()) {
      m_albumChapters[m_currentAlbumId] = m_currentTrackId;
    }
    saveSettings();
    emit progressUpdated(m_currentTrackId, position);
  }
}

void AudiobookPodcastService::onCurrentTrackChanged() {
  if (!m_playbackController) return;

  const Track track = m_playbackController->currentTrack();
  m_currentTrackId = track.id;
  m_currentAlbumId = track.albums.isEmpty() ? QString() : track.albums.first().id;
  m_lastSavedPosition = 0;

  // Если у главы или трека аудиокниги была сохранена позиция более 2 секунд, восстанавливаем
  const qint64 saved = savedPosition(m_currentTrackId);
  if (saved > 2000 && m_playerService != nullptr) {
    m_playerService->seek(saved);
  }
}

void AudiobookPodcastService::loadSettings() {
  KConfigGroup audiobooks = AppConfig::group(QStringLiteral("Audiobooks"));
  const QString albumJson = audiobooks.readEntry(QStringLiteral("albumChapters"), QString());
  if (!albumJson.isEmpty()) {
    m_albumChapters = QJsonDocument::fromJson(albumJson.toUtf8()).object();
  }
  const QString trackJson = audiobooks.readEntry(QStringLiteral("trackPositions"), QString());
  if (!trackJson.isEmpty()) {
    m_trackPositions = QJsonDocument::fromJson(trackJson.toUtf8()).object();
  }

  KConfigGroup podcasts = AppConfig::group(QStringLiteral("Podcasts"));
  const QString subJson = podcasts.readEntry(QStringLiteral("subscriptions"), QString());
  if (!subJson.isEmpty()) {
    m_subscriptions = QJsonDocument::fromJson(subJson.toUtf8()).object();
  }
}

void AudiobookPodcastService::saveSettings() {
  KConfigGroup audiobooks = AppConfig::group(QStringLiteral("Audiobooks"));
  audiobooks.writeEntry(QStringLiteral("albumChapters"),
                        QString::fromUtf8(QJsonDocument(m_albumChapters)
                                              .toJson(QJsonDocument::Compact)));
  audiobooks.writeEntry(QStringLiteral("trackPositions"),
                        QString::fromUtf8(QJsonDocument(m_trackPositions)
                                              .toJson(QJsonDocument::Compact)));
  audiobooks.sync();

  KConfigGroup podcasts = AppConfig::group(QStringLiteral("Podcasts"));
  podcasts.writeEntry(QStringLiteral("subscriptions"),
                      QString::fromUtf8(QJsonDocument(m_subscriptions)
                                            .toJson(QJsonDocument::Compact)));
  podcasts.sync();
}
