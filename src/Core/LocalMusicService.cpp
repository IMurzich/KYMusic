#include "LocalMusicService.h"
#include "../Playback/PlaybackController.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>

#include <taglib/audioproperties.h>
#include <taglib/fileref.h>
#include <taglib/tag.h>

LocalMusicService::LocalMusicService(PlaybackController *playbackController, QObject *parent)
    : QObject(parent), m_playbackController(playbackController) {
  loadSettings();
  startScan();
}

LocalMusicService::~LocalMusicService() = default;

QStringList LocalMusicService::musicDirectories() const {
  return m_musicDirectories;
}

QVariantList LocalMusicService::localTracks() const {
  return m_localTracksVariant;
}

int LocalMusicService::trackCount() const {
  return m_tracksList.size();
}

bool LocalMusicService::isScanning() const {
  return m_isScanning;
}

QString LocalMusicService::statusText() const {
  return m_statusText;
}

void LocalMusicService::addDirectory(const QString &path) {
  QString clean = QDir::cleanPath(path.trimmed());
  if (clean.startsWith(QStringLiteral("file://"))) {
    clean = QUrl(clean).toLocalFile();
  }
  if (clean.isEmpty() || !QDir(clean).exists() || m_musicDirectories.contains(clean)) {
    return;
  }
  m_musicDirectories.append(clean);
  saveSettings();
  emit musicDirectoriesChanged();
  startScan();
}

void LocalMusicService::removeDirectory(const QString &path) {
  QString clean = QDir::cleanPath(path.trimmed());
  if (clean.startsWith(QStringLiteral("file://"))) {
    clean = QUrl(clean).toLocalFile();
  }
  if (m_musicDirectories.removeAll(clean) > 0) {
    saveSettings();
    emit musicDirectoriesChanged();
    startScan();
  }
}

void LocalMusicService::rescan() {
  startScan();
}

void LocalMusicService::playLocalTrack(int index) {
  if (index < 0 || index >= m_tracksList.size() || m_playbackController == nullptr) {
    return;
  }
  m_playbackController->playFromSource(m_tracksList, index, QStringLiteral("Локальные файлы"), QStringLiteral("local"));
}

void LocalMusicService::playLocalTrackById(const QString &trackId) {
  for (int i = 0; i < m_tracksList.size(); ++i) {
    if (m_tracksList.at(i).id == trackId) {
      playLocalTrack(i);
      return;
    }
  }
}

void LocalMusicService::loadSettings() {
  QSettings settings;
  settings.beginGroup(QStringLiteral("LocalMusic"));
  m_musicDirectories = settings.value(QStringLiteral("directories")).toStringList();
  settings.endGroup();

  if (m_musicDirectories.isEmpty()) {
    const QStringList standard = QStandardPaths::standardLocations(QStandardPaths::MusicLocation);
    for (const QString &loc : standard) {
      if (QDir(loc).exists() && !m_musicDirectories.contains(loc)) {
        m_musicDirectories.append(loc);
      }
    }
    if (m_musicDirectories.isEmpty()) {
      m_musicDirectories.append(QDir::homePath() + QStringLiteral("/Music"));
    }
  }
}

void LocalMusicService::saveSettings() {
  QSettings settings;
  settings.beginGroup(QStringLiteral("LocalMusic"));
  settings.setValue(QStringLiteral("directories"), m_musicDirectories);
  settings.endGroup();
}

void LocalMusicService::startScan() {
  if (m_isScanning) return;
  m_isScanning = true;
  m_statusText = tr("Сканирование локальных папок...");
  emit scanningChanged();
  emit statusTextChanged();

  const QStringList dirsToScan = m_musicDirectories;

  QThread *workerThread = QThread::create([this, dirsToScan]() {
    QList<Track> foundTracks;
    QVariantList foundVariants;

    const QStringList extensions = {
        QStringLiteral("*.mp3"),  QStringLiteral("*.flac"), QStringLiteral("*.ogg"),
        QStringLiteral("*.m4a"),  QStringLiteral("*.wav"),  QStringLiteral("*.opus"),
        QStringLiteral("*.aac"),  QStringLiteral("*.wma")
    };

    for (const QString &dirPath : dirsToScan) {
      if (!QDir(dirPath).exists()) continue;

      QDirIterator it(dirPath, extensions, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
      while (it.hasNext()) {
        const QString filePath = it.next();
        const QFileInfo fi(filePath);

        QString title = fi.completeBaseName();
        QString artist = QStringLiteral("Неизвестный исполнитель");
        QString album = fi.dir().dirName();
        qint64 durationMs = 0;

        TagLib::FileRef f(filePath.toUtf8().constData());
        if (!f.isNull() && f.tag()) {
          const TagLib::Tag *tag = f.tag();
          const QString t = QString::fromStdString(tag->title().toCString(true)).trimmed();
          const QString a = QString::fromStdString(tag->artist().toCString(true)).trimmed();
          const QString al = QString::fromStdString(tag->album().toCString(true)).trimmed();

          if (!t.isEmpty()) title = t;
          if (!a.isEmpty()) artist = a;
          if (!al.isEmpty()) album = al;

          if (f.audioProperties()) {
            durationMs = static_cast<qint64>(f.audioProperties()->lengthInMilliseconds());
            if (durationMs <= 0) {
              durationMs = static_cast<qint64>(f.audioProperties()->lengthInSeconds()) * 1000;
            }
          }
        }

        const QString trackId = QStringLiteral("local:") +
            QString::fromUtf8(QCryptographicHash::hash(filePath.toUtf8(), QCryptographicHash::Md5).toHex());

        Track track;
        track.id = trackId;
        track.title = title;
        track.available = true;
        track.durationMs = durationMs;
        track.url = QUrl::fromLocalFile(filePath).toString();

        Artist artistObj;
        artistObj.id = QStringLiteral("local_artist");
        artistObj.name = artist;
        track.artists.append(artistObj);

        Album albumObj;
        albumObj.id = QStringLiteral("local_album");
        albumObj.title = album;
        track.albums.append(albumObj);

        foundTracks.append(track);

        QVariantMap vm;
        vm.insert(QStringLiteral("id"), trackId);
        vm.insert(QStringLiteral("title"), title);
        vm.insert(QStringLiteral("artist"), artist);
        vm.insert(QStringLiteral("album"), album);
        vm.insert(QStringLiteral("durationMs"), durationMs);
        vm.insert(QStringLiteral("filePath"), filePath);
        vm.insert(QStringLiteral("url"), track.url);
        foundVariants.append(vm);
      }
    }

    QMetaObject::invokeMethod(this, [this, foundTracks, foundVariants]() {
      m_tracksList = foundTracks;
      m_localTracksVariant = foundVariants;
      m_isScanning = false;
      m_statusText = tr("Найдено локальных треков: %1").arg(m_tracksList.size());
      emit localTracksChanged();
      emit scanningChanged();
      emit statusTextChanged();
    });
  });

  connect(workerThread, &QThread::finished, workerThread, &QObject::deleteLater);
  workerThread->start();
}
