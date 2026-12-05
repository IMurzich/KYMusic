#pragma once

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>

class PlayerService;
class PlaybackController;

class AudiobookPodcastService : public QObject {
  Q_OBJECT

  Q_PROPERTY(QVariantList subscribedPodcasts READ subscribedPodcastsList NOTIFY subscriptionsChanged)
  Q_PROPERTY(qreal playbackRate READ playbackRate WRITE setPlaybackRate NOTIFY playbackRateChanged)

public:
  explicit AudiobookPodcastService(PlaybackController *playbackController,
                                   PlayerService *playerService,
                                   QObject *parent = nullptr);
  ~AudiobookPodcastService() override;

  qreal playbackRate() const;
  void setPlaybackRate(qreal rate);

  // Прогресс по главам / аудиокнигам
  Q_INVOKABLE qint64 savedPosition(const QString &trackId) const;
  Q_INVOKABLE void savePosition(const QString &albumId, const QString &trackId, qint64 positionMs);
  Q_INVOKABLE QString lastPlayedChapter(const QString &albumId) const;
  Q_INVOKABLE double chapterProgress(const QString &trackId, qint64 durationMs) const;
  Q_INVOKABLE void resetProgress(const QString &albumId);

  // Подписки на подкасты
  Q_INVOKABLE bool isSubscribed(const QString &podcastId) const;
  Q_INVOKABLE void toggleSubscription(const QString &podcastId, const QString &title,
                                     const QString &coverUri);
  Q_INVOKABLE void subscribe(const QString &podcastId, const QString &title,
                            const QString &coverUri);
  Q_INVOKABLE void unsubscribe(const QString &podcastId);
  Q_INVOKABLE QVariantList subscribedPodcastsList() const;

  // Системные уведомления KDE (KNotification)
  Q_INVOKABLE void notifyNewEpisode(const QString &podcastTitle, const QString &episodeTitle);

signals:
  void subscriptionsChanged();
  void progressUpdated(const QString &trackId, qint64 positionMs);
  void playbackRateChanged();
  void notificationTriggered(const QString &title, const QString &message);

private slots:
  void onPositionChanged(qint64 position);
  void onCurrentTrackChanged();

private:
  void loadSettings();
  void saveSettings();

  PlaybackController *m_playbackController = nullptr;
  PlayerService *m_playerService = nullptr;

  // albumId -> last trackId
  QJsonObject m_albumChapters;
  // trackId -> positionMs
  QJsonObject m_trackPositions;
  // podcastId -> { id, title, coverUri, subscribedAt }
  QJsonObject m_subscriptions;

  qint64 m_lastSavedPosition = 0;
  QString m_currentTrackId;
  QString m_currentAlbumId;
};
