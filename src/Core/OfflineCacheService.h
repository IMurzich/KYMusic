#pragma once

#include <QJsonObject>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QSet>
#include <QString>
#include <QVariantList>

#include "../Models/Track.h"

class TrackService;
class QNetworkReply;

class OfflineCacheService : public QObject {
  Q_OBJECT

  Q_PROPERTY(bool isOfflineMode READ isOfflineMode WRITE setOfflineMode NOTIFY offlineModeChanged)
  Q_PROPERTY(int activeDownloadsCount READ activeDownloadsCount NOTIFY activeDownloadsCountChanged)
  Q_PROPERTY(int totalQueueCount READ totalQueueCount NOTIFY activeDownloadsCountChanged)
  Q_PROPERTY(double totalProgress READ totalProgress NOTIFY progressChanged)
  Q_PROPERTY(QString currentDownloadingTitle READ currentDownloadingTitle NOTIFY progressChanged)
  Q_PROPERTY(qint64 totalCachedBytes READ totalCachedBytes NOTIFY cacheUpdated)
  Q_PROPERTY(QString totalCachedSizeFormatted READ totalCachedSizeFormatted NOTIFY cacheUpdated)
  Q_PROPERTY(QVariantList cachedTracks READ cachedTracksList NOTIFY cacheUpdated)

public:
  explicit OfflineCacheService(TrackService *trackService, QObject *parent = nullptr);
  ~OfflineCacheService() override;

  bool isOfflineMode() const;
  void setOfflineMode(bool offline);

  int activeDownloadsCount() const;
  int totalQueueCount() const;
  double totalProgress() const;
  QString currentDownloadingTitle() const;

  qint64 totalCachedBytes() const;
  QString totalCachedSizeFormatted() const;

  Q_INVOKABLE bool isTrackCached(const QString &trackId) const;
  Q_INVOKABLE QString cachedTrackPath(const QString &trackId) const;
  Q_INVOKABLE bool isAlbumCached(const QString &albumId) const;
  Q_INVOKABLE bool isPlaylistCached(const QString &playlistId) const;

  Q_INVOKABLE void downloadTrack(const Track &track);
  Q_INVOKABLE void downloadAlbum(const QString &albumId, const QString &title,
                                 const QString &coverUri, const QList<Track> &tracks);
  Q_INVOKABLE void downloadPlaylist(const QString &playlistId, const QString &title,
                                    const QString &coverUri, const QList<Track> &tracks);

  Q_INVOKABLE void removeCachedTrack(const QString &trackId);
  Q_INVOKABLE void removeCachedAlbum(const QString &albumId);
  Q_INVOKABLE void removeCachedPlaylist(const QString &playlistId);
  Q_INVOKABLE void clearOfflineCache();

  Q_INVOKABLE QVariantList cachedTracksList() const;
  Q_INVOKABLE QVariantList cachedAlbumsList() const;
  Q_INVOKABLE QVariantList cachedPlaylistsList() const;

signals:
  void offlineModeChanged(bool isOffline);
  void activeDownloadsCountChanged();
  void progressChanged();
  void cacheUpdated();
  void trackCached(const QString &trackId);
  void albumCached(const QString &albumId);
  void playlistCached(const QString &playlistId);
  void downloadError(const QString &trackTitle, const QString &errorMessage);

private:
  struct QueueItem {
    Track track;
    QString associatedAlbumId;
    QString associatedPlaylistId;
  };

  void loadRegistry();
  void saveRegistry();
  void processQueue();
  void startDownloadTrack(const QueueItem &item);
  void onDownloadUrlReceived(const QString &trackId, const QString &url, const QString &codec);
  void finishCurrentDownload(bool success);

  TrackService *m_trackService = nullptr;
  QNetworkAccessManager *m_network = nullptr;

  QString m_offlineDir;
  QString m_audioDir;
  QString m_coversDir;
  QString m_registryFilePath;

  QJsonObject m_tracksRegistry;
  QJsonObject m_albumsRegistry;
  QJsonObject m_playlistsRegistry;

  QSet<QString> m_cachedTrackIds;
  QQueue<QueueItem> m_downloadQueue;
  QueueItem m_currentDownloadingItem;
  bool m_isDownloading = false;
  double m_currentTrackProgress = 0.0;
  int m_totalQueueInitialCount = 0;
  bool m_offlineMode = false;

  QPointer<QNetworkReply> m_currentDownloadReply;
};
