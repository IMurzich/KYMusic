#pragma once

#include <QObject>
#include <QString>

class SystemMediaControls : public QObject {
  Q_OBJECT

public:
  enum class PlaybackStatus { Stopped, Playing, Paused };

  struct Metadata {
    QString title;
    QString artist;
    QString album;
    QString coverUrl;
    qint64 durationMs = 0;
    QString trackId;
  };

  explicit SystemMediaControls(QObject *parent = nullptr);
  ~SystemMediaControls() override;

  // Включает/выключает платформенную реализацию.
  // Вызов до setMetadata настраивает контролы (например, регистрирует D-Bus).
  void setEnabled(bool enabled);
  bool isEnabled() const;
  void setMetadata(const Metadata &metadata);
  void setPlaybackStatus(PlaybackStatus status);
  void setPosition(qint64 positionMs);
  void setDuration(qint64 durationMs);

  // Громкость в долях от 0.0 до 1.0.
  void setVolume(double volume);
  double volume() const;

  // LoopStatus в терминах MPRIS: "None" | "Playlist" | "Track".
  void setLoopStatus(const QString &loopStatus);
  void setShuffle(bool enabled);

signals:
  void togglePlayPauseRequested();
  void playRequested();
  void pauseRequested();
  void nextRequested();
  void previousRequested();
  void seekRequested(qint64 positionMs);
  void setLoopStatusRequested(const QString &loopStatus);
  void setShuffleRequested(bool enabled);
  void volumeRequested(double volume);
  void raiseRequested();
  void quitRequested();

protected:
  virtual void platformSetEnabled(bool enabled) = 0;
  virtual void platformSetMetadata(const Metadata &metadata) = 0;
  virtual void platformSetPlaybackStatus(PlaybackStatus status) = 0;
  virtual void platformSetPosition(qint64 positionMs) = 0;
  virtual void platformSetDuration(qint64 durationMs) = 0;

  // По умолчанию no-op; переопределяют MPRIS и другие платформы.
  virtual void platformSetLoopStatus(const QString &loopStatus);
  virtual void platformSetShuffle(bool enabled);
  virtual void platformSetVolume(double volume);

protected:
  bool m_enabled = false;
  Metadata m_metadata;
  PlaybackStatus m_status = PlaybackStatus::Stopped;
  qint64 m_positionMs = 0;
  qint64 m_durationMs = 0;
  double m_volume = 1.0;
  QString m_loopStatus = QStringLiteral("None");
  bool m_shuffle = false;

  // Аксессоры для платформенных реализаций (MPRIS Impl).
  const Metadata &mediaMetadata() const { return m_metadata; }
  PlaybackStatus mediaPlaybackStatus() const { return m_status; }
  qint64 mediaPositionMs() const { return m_positionMs; }
  qint64 mediaDurationMs() const { return m_durationMs; }
  double mediaVolume() const { return m_volume; }
  const QString &mediaLoopStatus() const { return m_loopStatus; }
  bool mediaShuffle() const { return m_shuffle; }
};