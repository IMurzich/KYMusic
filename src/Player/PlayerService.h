#pragma once

#include <QAudioDevice>
#include <QAudioOutput>
#include <QIODevice>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>

// Воспроизведение трека.
//
// Держит два голоса (плеер + выход): один играет, второй нужен, чтобы
// перейти в следующий трек перекрёстным затуханием, не обрывая текущий.
// Сигналы и позиция относятся только к активному голосу; затухающий
// молчит для внешнего мира, его глушат и останавливают в конце перехода.
class PlayerService : public QObject {
  Q_OBJECT

  Q_PROPERTY(qreal playbackRate READ playbackRate WRITE setPlaybackRate NOTIFY playbackRateChanged)

public:
  explicit PlayerService(QObject *parent = nullptr);

  bool isPlaying() const;
  QString currentUrl() const;
  qint64 position() const;
  qint64 duration() const;
  float volume() const;
  bool isMuted() const;
  qreal playbackRate() const;

  // Длительность перекрёстного затухания: 0 — переход встык, как раньше.
  int crossfadeMs() const;
  void setCrossfadeMs(int milliseconds);

  bool isCrossfading() const;

public slots:
  void play();
  void playUrl(const QString &url);
  void playUrlFrom(const QString &url, qint64 positionMs);
  void playDevice(QIODevice *device);
  void playDeviceFrom(QIODevice *device, qint64 positionMs);

  // Плавный переход в другой источник: уходящий голос гаснет, приходящий
  // набирает громкость за crossfadeMs. Активным приходящий становится
  // сразу, поэтому интерфейс показывает уже следующий трек.
  void playUrlFading(const QString &url);
  void playDeviceFading(QIODevice *device);

  void setTrackDuration(qint64 durationMs);
  void pause();
  void resume();
  void stop();
  // Останавливает оба голоса и отпускает источники: после закрытия станции
  // или смены аккаунта нажатие Play не должно запускать старый трек.
  void clearSources();
  void repeatCurrentTrack();
  void togglePlayback();
  void seek(qint64 position);
  void setVolume(float volume);
  void setMuted(bool muted);
  void toggleMute();

  // Явный выбор устройства вывода; пустой id — системное устройство по
  // умолчанию. Предпочтение помнится, даже если устройства сейчас нет:
  // когда оно появится, выход перейдёт на него.
  void setPreferredAudioOutput(const QByteArray &id);
  QByteArray preferredAudioOutputId() const;
  QAudioDevice audioDevice() const;

  void setPlaybackRate(qreal rate);

signals:
  void playbackRateChanged();
  void audioDeviceChanged();
  // Устройства вывода пересмотрены после успокоения событий или смены
  // предпочтения. К этому моменту кэш списка устройств уже обновлён.
  void audioOutputsChanged();
  void playingChanged();
  void playbackStarted();
  void playbackPaused();
  void playbackStopped();
  void playbackFinished();
  void currentUrlChanged();
  void positionChanged(qint64 position);
  void durationChanged(qint64 duration);
  void errorOccurred(const QString &message);
  void volumeChanged();
  void mutedChanged();

  // Переход закончился: уходящий голос остановлен.
  void crossfadeFinished();

  // Переход прерван (выбран другой трек, повтор или остановка): уходящий
  // голос погашен досрочно, crossfadeFinished не будет.
  void crossfadeCancelled();

private:
  void applyVolume();
  void applyAudioOutput();
  void applyPendingAudioOutput();
  void startFade();
  void finishFade();
  void cancelFade();
  void stopVoice(bool second, bool clearSource);
  void playOnActiveVoice(const QString &url, QIODevice *device, qint64 startPositionMs);

  // Голос, который сейчас играет, и голос, который молчит и ждёт перехода.
  QMediaPlayer &activePlayer();
  QAudioOutput &activeOutput();
  QMediaPlayer &idlePlayer();
  QAudioOutput &idleOutput();

  // Создан до голосов: устройства нужны, пока живы выходы.
  QMediaDevices m_mediaDevices;

  QMediaPlayer m_player;
  QAudioOutput m_audioOutput;
  QMediaPlayer m_secondPlayer;
  QAudioOutput m_secondOutput;

  QTimer m_fadeTimer;
  QTimer m_audioOutputTimer;

  // Какой голос считается активным и идёт ли сейчас переход.
  bool m_secondVoiceActive = false;
  bool m_fading = false;
  bool m_fadeFromSecond = false;
  qint64 m_fadeElapsedMs = 0;
  int m_crossfadeMs = 0;

  // Пусто — системное устройство по умолчанию.
  QByteArray m_preferredAudioOutputId;

  float m_volume = 1.0f;
  bool m_muted = false;
  qreal m_playbackRate = 1.0;

  QString m_currentUrl;
  qint64 m_trackDurationMs = -1;

  // Устройства источников: держим их, пока трек играет.
  QPointer<QIODevice> m_sourceDevice;
  QPointer<QIODevice> m_secondSourceDevice;
};
