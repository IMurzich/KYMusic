#include "OfflineCacheService.h"
#include "../Download/TagWriter.h"
#include "../Yandex/Catalog/TrackService.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>

namespace {

QString normalizeCodecExt(const QString &codec) {
  const QString c = codec.trimmed().toLower();
  if (c == QLatin1String("flac")) return QStringLiteral("flac");
  if (c == QLatin1String("mp3")) return QStringLiteral("mp3");
  if (c == QLatin1String("aac") || c == QLatin1String("m4a")) return QStringLiteral("m4a");
  if (c == QLatin1String("opus")) return QStringLiteral("opus");
  return QStringLiteral("mp3");
}

QString trackArtistName(const Track &track) {
  if (track.artists.isEmpty()) return {};
  QStringList names;
  for (const Artist &a : track.artists) names.append(a.name);
  return names.join(QStringLiteral(", "));
}

QString trackAlbumTitle(const Track &track) {
  return track.albums.isEmpty() ? QString() : track.albums.first().title;
}

QString trackAlbumId(const Track &track) {
  return track.albums.isEmpty() ? QString() : track.albums.first().id;
}

} // namespace

OfflineCacheService::OfflineCacheService(TrackService *trackService, QObject *parent)
    : QObject(parent),
      m_trackService(trackService),
      m_network(new QNetworkAccessManager(this)) {
  m_offlineDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
                 QStringLiteral("/offline");
  m_audioDir = m_offlineDir + QStringLiteral("/audio");
  m_coversDir = m_offlineDir + QStringLiteral("/covers");
  m_registryFilePath = m_offlineDir + QStringLiteral("/offline_registry.json");

  QDir().mkpath(m_audioDir);
  QDir().mkpath(m_coversDir);

  loadRegistry();

  if (m_trackService) {
    connect(m_trackService, &TrackService::downloadUrlReceived, this,
            &OfflineCacheService::onDownloadUrlReceived);
  }
}

OfflineCacheService::~OfflineCacheService() {
  if (m_currentDownloadReply) {
    m_currentDownloadReply->abort();
  }
}

bool OfflineCacheService::isOfflineMode() const {
  return m_offlineMode;
}

void OfflineCacheService::setOfflineMode(bool offline) {
  if (m_offlineMode == offline) return;
  m_offlineMode = offline;
  emit offlineModeChanged(m_offlineMode);
}

int OfflineCacheService::activeDownloadsCount() const {
  return m_isDownloading ? (m_downloadQueue.size() + 1) : 0;
}

int OfflineCacheService::totalQueueCount() const {
  return m_totalQueueInitialCount;
}

double OfflineCacheService::totalProgress() const {
  if (m_totalQueueInitialCount <= 0) return 0.0;
  const int completed = m_totalQueueInitialCount - (m_downloadQueue.size() + (m_isDownloading ? 1 : 0));
  const double base = static_cast<double>(completed) / static_cast<double>(m_totalQueueInitialCount);
  const double currentContribution = (m_isDownloading ? m_currentTrackProgress : 0.0) / static_cast<double>(m_totalQueueInitialCount);
  return qBound(0.0, base + currentContribution, 1.0);
}

QString OfflineCacheService::currentDownloadingTitle() const {
  if (!m_isDownloading) return {};
  return m_currentDownloadingItem.track.title;
}

bool OfflineCacheService::isTrackCached(const QString &trackId) const {
  if (trackId.isEmpty()) return false;
  const QString cleanId = trackId.contains(QLatin1Char(':')) ? trackId.section(QLatin1Char(':'), 0, 0) : trackId;
  if (!m_cachedTrackIds.contains(cleanId)) return false;
  const QString path = cachedTrackPath(cleanId);
  return !path.isEmpty() && QFile::exists(path);
}

QString OfflineCacheService::cachedTrackPath(const QString &trackId) const {
  if (trackId.isEmpty()) return {};
  const QString cleanId = trackId.contains(QLatin1Char(':')) ? trackId.section(QLatin1Char(':'), 0, 0) : trackId;
  const QJsonObject trackObj = m_tracksRegistry.value(cleanId).toObject();
  if (trackObj.isEmpty()) return {};
  return trackObj.value(QStringLiteral("filePath")).toString();
}

bool OfflineCacheService::isAlbumCached(const QString &albumId) const {
  if (albumId.isEmpty()) return false;
  const QJsonObject albumObj = m_albumsRegistry.value(albumId).toObject();
  if (albumObj.isEmpty()) return false;
  const QJsonArray trackIds = albumObj.value(QStringLiteral("trackIds")).toArray();
  if (trackIds.isEmpty()) return false;
  for (const auto &val : trackIds) {
    if (!isTrackCached(val.toString())) return false;
  }
  return true;
}

bool OfflineCacheService::isPlaylistCached(const QString &playlistId) const {
  if (playlistId.isEmpty()) return false;
  const QJsonObject plObj = m_playlistsRegistry.value(playlistId).toObject();
  if (plObj.isEmpty()) return false;
  const QJsonArray trackIds = plObj.value(QStringLiteral("trackIds")).toArray();
  if (trackIds.isEmpty()) return false;
  for (const auto &val : trackIds) {
    if (!isTrackCached(val.toString())) return false;
  }
  return true;
}

void OfflineCacheService::downloadTrack(const Track &track) {
  if (track.id.isEmpty() || isTrackCached(track.id)) return;
  m_downloadQueue.enqueue({track, {}, {}});
  m_totalQueueInitialCount = m_downloadQueue.size() + (m_isDownloading ? 1 : 0);
  emit activeDownloadsCountChanged();
  emit progressChanged();
  processQueue();
}

void OfflineCacheService::downloadAlbum(const QString &albumId, const QString &title,
                                       const QString &coverUri, const QList<Track> &tracks) {
  if (tracks.isEmpty()) return;
  QJsonArray trackIdsArray;
  for (const Track &t : tracks) {
    trackIdsArray.append(t.id);
    if (!isTrackCached(t.id)) {
      m_downloadQueue.enqueue({t, albumId, {}});
    }
  }

  QJsonObject albumObj;
  albumObj[QStringLiteral("id")] = albumId;
  albumObj[QStringLiteral("title")] = title;
  albumObj[QStringLiteral("coverUri")] = coverUri;
  albumObj[QStringLiteral("trackIds")] = trackIdsArray;
  m_albumsRegistry[albumId] = albumObj;
  saveRegistry();

  m_totalQueueInitialCount = m_downloadQueue.size() + (m_isDownloading ? 1 : 0);
  emit activeDownloadsCountChanged();
  emit progressChanged();
  processQueue();
}

void OfflineCacheService::downloadPlaylist(const QString &playlistId, const QString &title,
                                          const QString &coverUri, const QList<Track> &tracks) {
  if (tracks.isEmpty()) return;
  QJsonArray trackIdsArray;
  for (const Track &t : tracks) {
    trackIdsArray.append(t.id);
    if (!isTrackCached(t.id)) {
      m_downloadQueue.enqueue({t, {}, playlistId});
    }
  }

  QJsonObject plObj;
  plObj[QStringLiteral("id")] = playlistId;
  plObj[QStringLiteral("title")] = title;
  plObj[QStringLiteral("coverUri")] = coverUri;
  plObj[QStringLiteral("trackIds")] = trackIdsArray;
  m_playlistsRegistry[playlistId] = plObj;
  saveRegistry();

  m_totalQueueInitialCount = m_downloadQueue.size() + (m_isDownloading ? 1 : 0);
  emit activeDownloadsCountChanged();
  emit progressChanged();
  processQueue();
}

void OfflineCacheService::removeCachedTrack(const QString &trackId) {
  const QString cleanId = trackId.contains(QLatin1Char(':')) ? trackId.section(QLatin1Char(':'), 0, 0) : trackId;
  const QString path = cachedTrackPath(cleanId);
  if (!path.isEmpty() && QFile::exists(path)) {
    QFile::remove(path);
  }
  m_tracksRegistry.remove(cleanId);
  m_cachedTrackIds.remove(cleanId);
  saveRegistry();
  emit cacheUpdated();
}

void OfflineCacheService::removeCachedAlbum(const QString &albumId) {
  const QJsonObject albumObj = m_albumsRegistry.value(albumId).toObject();
  const QJsonArray trackIds = albumObj.value(QStringLiteral("trackIds")).toArray();
  for (const auto &val : trackIds) {
    removeCachedTrack(val.toString());
  }
  m_albumsRegistry.remove(albumId);
  saveRegistry();
  emit cacheUpdated();
}

void OfflineCacheService::removeCachedPlaylist(const QString &playlistId) {
  const QJsonObject plObj = m_playlistsRegistry.value(playlistId).toObject();
  const QJsonArray trackIds = plObj.value(QStringLiteral("trackIds")).toArray();
  for (const auto &val : trackIds) {
    removeCachedTrack(val.toString());
  }
  m_playlistsRegistry.remove(playlistId);
  saveRegistry();
  emit cacheUpdated();
}

void OfflineCacheService::clearOfflineCache() {
  QDir(m_audioDir).removeRecursively();
  QDir().mkpath(m_audioDir);
  m_tracksRegistry = QJsonObject();
  m_albumsRegistry = QJsonObject();
  m_playlistsRegistry = QJsonObject();
  m_cachedTrackIds.clear();
  saveRegistry();
  emit cacheUpdated();
}

qint64 OfflineCacheService::totalCachedBytes() const {
  qint64 total = 0;
  QDir dir(m_audioDir);
  const auto entries = dir.entryInfoList(QDir::Files);
  for (const auto &fi : entries) {
    total += fi.size();
  }
  return total;
}

QString OfflineCacheService::totalCachedSizeFormatted() const {
  const qint64 bytes = totalCachedBytes();
  if (bytes < 1024 * 1024) {
    return QString::number(bytes / 1024) + QStringLiteral(" КБ");
  }
  if (bytes < 1024LL * 1024 * 1024) {
    return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + QStringLiteral(" МБ");
  }
  return QString::number(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 2) + QStringLiteral(" ГБ");
}

QVariantList OfflineCacheService::cachedTracksList() const {
  QVariantList list;
  for (auto it = m_tracksRegistry.begin(); it != m_tracksRegistry.end(); ++it) {
    list.append(it.value().toObject().toVariantMap());
  }
  return list;
}

QVariantList OfflineCacheService::cachedAlbumsList() const {
  QVariantList list;
  for (auto it = m_albumsRegistry.begin(); it != m_albumsRegistry.end(); ++it) {
    list.append(it.value().toObject().toVariantMap());
  }
  return list;
}

QVariantList OfflineCacheService::cachedPlaylistsList() const {
  QVariantList list;
  for (auto it = m_playlistsRegistry.begin(); it != m_playlistsRegistry.end(); ++it) {
    list.append(it.value().toObject().toVariantMap());
  }
  return list;
}

void OfflineCacheService::processQueue() {
  if (m_isDownloading || m_downloadQueue.isEmpty()) {
    if (m_downloadQueue.isEmpty() && !m_isDownloading) {
      m_totalQueueInitialCount = 0;
      emit activeDownloadsCountChanged();
      emit progressChanged();
    }
    return;
  }

  m_isDownloading = true;
  m_currentTrackProgress = 0.0;
  m_currentDownloadingItem = m_downloadQueue.dequeue();
  emit activeDownloadsCountChanged();
  emit progressChanged();

  startDownloadTrack(m_currentDownloadingItem);
}

void OfflineCacheService::startDownloadTrack(const QueueItem &item) {
  if (m_trackService == nullptr) {
    finishCurrentDownload(false);
    return;
  }

  const QString cleanId = item.track.id.contains(QLatin1Char(':'))
                              ? item.track.id.section(QLatin1Char(':'), 0, 0)
                              : item.track.id;
  m_trackService->loadDownloadUrl(cleanId);
}

void OfflineCacheService::onDownloadUrlReceived(const QString &trackId, const QString &url,
                                               const QString &codec) {
  if (!m_isDownloading) return;
  const QString cleanCurrentId = m_currentDownloadingItem.track.id.contains(QLatin1Char(':'))
                                    ? m_currentDownloadingItem.track.id.section(QLatin1Char(':'), 0, 0)
                                    : m_currentDownloadingItem.track.id;
  if (trackId != cleanCurrentId) return;

  if (url.isEmpty()) {
    finishCurrentDownload(false);
    return;
  }

  const QString ext = normalizeCodecExt(codec);
  const QString finalPath = m_audioDir + QLatin1Char('/') + cleanCurrentId + QLatin1Char('.') + ext;
  const QString tempPath = finalPath + QStringLiteral(".part");

  QNetworkRequest request{QUrl(url)};
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                       QNetworkRequest::NoLessSafeRedirectPolicy);

  QNetworkReply *reply = m_network->get(request);
  m_currentDownloadReply = reply;

  QFile *file = new QFile(tempPath);
  if (!file->open(QIODevice::WriteOnly)) {
    delete file;
    reply->deleteLater();
    finishCurrentDownload(false);
    return;
  }

  connect(reply, &QNetworkReply::readyRead, this, [reply, file]() {
    file->write(reply->readAll());
  });

  connect(reply, &QNetworkReply::downloadProgress, this,
          [this](qint64 received, qint64 total) {
            if (total > 0) {
              m_currentTrackProgress = static_cast<double>(received) / static_cast<double>(total);
              emit progressChanged();
            }
          });

  connect(reply, &QNetworkReply::finished, this, [this, reply, file, finalPath, tempPath, cleanCurrentId, ext]() {
    file->flush();
    file->close();
    delete file;

    const bool error = (reply->error() != QNetworkReply::NoError);
    reply->deleteLater();

    if (error) {
      QFile::remove(tempPath);
      finishCurrentDownload(false);
      return;
    }

    const QString artist = trackArtistName(m_currentDownloadingItem.track);
    const QString album = trackAlbumTitle(m_currentDownloadingItem.track);
    const QString albumId = trackAlbumId(m_currentDownloadingItem.track);

    // Записываем теги TagLib
    TagWriter::writeTags(tempPath,
                         m_currentDownloadingItem.track.title,
                         artist,
                         album,
                         1, false,
                         static_cast<int>(m_currentDownloadingItem.track.durationMs / 1000),
                         QByteArray(), QString());

    if (QFile::exists(finalPath)) {
      QFile::remove(finalPath);
    }
    if (!QFile::rename(tempPath, finalPath)) {
      QFile::remove(tempPath);
      finishCurrentDownload(false);
      return;
    }

    // Обновляем реестр
    QJsonObject trackObj;
    trackObj[QStringLiteral("id")] = cleanCurrentId;
    trackObj[QStringLiteral("title")] = m_currentDownloadingItem.track.title;
    trackObj[QStringLiteral("artist")] = artist;
    trackObj[QStringLiteral("album")] = album;
    trackObj[QStringLiteral("albumId")] = albumId;
    trackObj[QStringLiteral("durationMs")] = static_cast<qint64>(m_currentDownloadingItem.track.durationMs);
    trackObj[QStringLiteral("coverUri")] = m_currentDownloadingItem.track.coverUri;
    trackObj[QStringLiteral("filePath")] = finalPath;
    trackObj[QStringLiteral("codec")] = ext;

    m_tracksRegistry[cleanCurrentId] = trackObj;
    m_cachedTrackIds.insert(cleanCurrentId);
    saveRegistry();

    emit trackCached(cleanCurrentId);
    if (!m_currentDownloadingItem.associatedAlbumId.isEmpty() && isAlbumCached(m_currentDownloadingItem.associatedAlbumId)) {
      emit albumCached(m_currentDownloadingItem.associatedAlbumId);
    }
    if (!m_currentDownloadingItem.associatedPlaylistId.isEmpty() && isPlaylistCached(m_currentDownloadingItem.associatedPlaylistId)) {
      emit playlistCached(m_currentDownloadingItem.associatedPlaylistId);
    }
    emit cacheUpdated();

    finishCurrentDownload(true);
  });
}

void OfflineCacheService::finishCurrentDownload(bool success) {
  Q_UNUSED(success);
  m_isDownloading = false;
  m_currentTrackProgress = 0.0;
  m_currentDownloadReply = nullptr;
  emit activeDownloadsCountChanged();
  emit progressChanged();

  // Следующий в очереди
  processQueue();
}

void OfflineCacheService::loadRegistry() {
  QFile file(m_registryFilePath);
  if (!file.open(QIODevice::ReadOnly)) return;

  const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
  const QJsonObject root = doc.object();
  m_tracksRegistry = root.value(QStringLiteral("tracks")).toObject();
  m_albumsRegistry = root.value(QStringLiteral("albums")).toObject();
  m_playlistsRegistry = root.value(QStringLiteral("playlists")).toObject();

  m_cachedTrackIds.clear();
  for (auto it = m_tracksRegistry.begin(); it != m_tracksRegistry.end(); ++it) {
    const QString path = it.value().toObject().value(QStringLiteral("filePath")).toString();
    if (!path.isEmpty() && QFile::exists(path)) {
      m_cachedTrackIds.insert(it.key());
    }
  }
}

void OfflineCacheService::saveRegistry() {
  QJsonObject root;
  root[QStringLiteral("tracks")] = m_tracksRegistry;
  root[QStringLiteral("albums")] = m_albumsRegistry;
  root[QStringLiteral("playlists")] = m_playlistsRegistry;

  QFile file(m_registryFilePath);
  if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
  }
}
