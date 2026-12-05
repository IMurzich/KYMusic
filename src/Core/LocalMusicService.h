#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include "../Models/Track.h"

class PlaybackController;

class LocalMusicService : public QObject {
  Q_OBJECT

  Q_PROPERTY(QStringList musicDirectories READ musicDirectories NOTIFY musicDirectoriesChanged)
  Q_PROPERTY(QVariantList localTracks READ localTracks NOTIFY localTracksChanged)
  Q_PROPERTY(int trackCount READ trackCount NOTIFY localTracksChanged)
  Q_PROPERTY(bool isScanning READ isScanning NOTIFY scanningChanged)
  Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)

public:
  explicit LocalMusicService(PlaybackController *playbackController, QObject *parent = nullptr);
  ~LocalMusicService() override;

  QStringList musicDirectories() const;
  QVariantList localTracks() const;
  int trackCount() const;
  bool isScanning() const;
  QString statusText() const;

  const QList<Track> &tracks() const { return m_tracksList; }

  Q_INVOKABLE void addDirectory(const QString &path);
  Q_INVOKABLE void removeDirectory(const QString &path);
  Q_INVOKABLE void rescan();
  Q_INVOKABLE void playLocalTrack(int index);
  Q_INVOKABLE void playLocalTrackById(const QString &trackId);

signals:
  void musicDirectoriesChanged();
  void localTracksChanged();
  void scanningChanged();
  void statusTextChanged();

private:
  void loadSettings();
  void saveSettings();
  void startScan();

  PlaybackController *m_playbackController = nullptr;
  QStringList m_musicDirectories;
  QList<Track> m_tracksList;
  QVariantList m_localTracksVariant;
  bool m_isScanning = false;
  QString m_statusText;
};
