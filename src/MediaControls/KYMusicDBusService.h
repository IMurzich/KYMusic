#pragma once

#include <QDBusAbstractAdaptor>
#include <QObject>

class AppController;

class KYMusicDBusAdaptor : public QDBusAbstractAdaptor {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.kde.kymusic")

  Q_PROPERTY(bool Liked READ isLiked NOTIFY likedChanged)
  Q_PROPERTY(bool Disliked READ isDisliked NOTIFY dislikedChanged)
  Q_PROPERTY(double Volume READ volume WRITE setVolume NOTIFY volumeChanged)
  Q_PROPERTY(QString TrackId READ trackId NOTIFY trackChanged)
  Q_PROPERTY(QString TrackTitle READ trackTitle NOTIFY trackChanged)
  Q_PROPERTY(QString Artist READ artist NOTIFY trackChanged)
  Q_PROPERTY(QString Album READ album NOTIFY trackChanged)
  Q_PROPERTY(QString CoverUri READ coverUri NOTIFY trackChanged)
  Q_PROPERTY(bool Playing READ isPlaying NOTIFY playbackChanged)

public:
  explicit KYMusicDBusAdaptor(AppController *parent);

  bool isLiked() const;
  bool isDisliked() const;
  double volume() const;
  void setVolume(double vol);

  QString trackId() const;
  QString trackTitle() const;
  QString artist() const;
  QString album() const;
  QString coverUri() const;
  bool isPlaying() const;

public slots:
  void ToggleLike();
  void ToggleDislike();
  void StartMyWave();
  void StartWaveWithMode(const QString &mode);
  void ToggleMiniPlayer();
  void ShowMainWindow();

signals:
  void likedChanged(bool liked);
  void dislikedChanged(bool disliked);
  void volumeChanged(double volume);
  void trackChanged();
  void playbackChanged(bool playing);

private:
  AppController *m_appController = nullptr;
};

class KYMusicDBusService : public QObject {
  Q_OBJECT

public:
  explicit KYMusicDBusService(AppController *appController, QObject *parent = nullptr);
  ~KYMusicDBusService() override;

  bool registerService();
  void unregisterService();

private slots:
  void onCurrentTrackChanged();
  void onPlayingChanged();
  void onVolumeChanged();

private:
  AppController *m_appController = nullptr;
  KYMusicDBusAdaptor *m_adaptor = nullptr;
  bool m_registered = false;
};
