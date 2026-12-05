#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>

class PlaybackController;
class PlayerService;

class SleepTimerService : public QObject {
  Q_OBJECT

  Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
  Q_PROPERTY(int remainingSeconds READ remainingSeconds NOTIFY remainingSecondsChanged)
  Q_PROPERTY(Mode mode READ mode NOTIFY modeChanged)
  Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)

public:
  enum Mode {
    Off = 0,
    Minutes15 = 15,
    Minutes30 = 30,
    Minutes45 = 45,
    Minutes60 = 60,
    CustomMinutes = -1,
    EndOfTrack = -2
  };
  Q_ENUM(Mode)

  explicit SleepTimerService(PlaybackController *playbackController,
                             PlayerService *playerService,
                             QObject *parent = nullptr);
  ~SleepTimerService() override;

  bool isActive() const;
  int remainingSeconds() const;
  Mode mode() const;
  QString statusText() const;

public slots:
  void startTimer(int minutes);
  void startEndOfTrackTimer();
  void stopTimer();

signals:
  void activeChanged();
  void remainingSecondsChanged();
  void modeChanged();
  void statusTextChanged();
  void timerFinished();

private slots:
  void onTick();
  void onFadeTick();
  void onCurrentTrackChanged();

private:
  void startFadeOut();
  void finishTimer();

  PlaybackController *m_playbackController = nullptr;
  PlayerService *m_playerService = nullptr;

  Mode m_mode = Off;
  int m_remainingSeconds = 0;
  QTimer m_tickTimer;
  QTimer m_fadeTimer;

  // Параметры затухания звука (fade-out за 15 сек до паузы)
  bool m_fadingOut = false;
  float m_savedVolume = 1.0f;
  int m_fadeStepsRemaining = 0;
  static constexpr int kFadeDurationSeconds = 15;
  static constexpr int kFadeIntervalMs = 250;
};
