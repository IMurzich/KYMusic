#pragma once

#include <QObject>

class PlaybackController;

class SystemPowerWatcher : public QObject {
  Q_OBJECT

public:
  explicit SystemPowerWatcher(PlaybackController *playbackController, QObject *parent = nullptr);
  ~SystemPowerWatcher() override;

  bool isPausedBySleep() const;

signals:
  void systemPreparingForSleep();
  void systemWokeUp();

private slots:
  void onPrepareForSleep(bool goingToSleep);

private:
  PlaybackController *m_playbackController = nullptr;
  bool m_pausedBySleep = false;
};
