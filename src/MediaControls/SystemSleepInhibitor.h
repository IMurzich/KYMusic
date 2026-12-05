#pragma once

#include <QObject>

#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
#include <QDBusUnixFileDescriptor>
#endif

class PlaybackController;

class SystemSleepInhibitor : public QObject {
  Q_OBJECT

public:
  explicit SystemSleepInhibitor(PlaybackController *playbackController, QObject *parent = nullptr);
  ~SystemSleepInhibitor() override;

  bool isInhibited() const;

public slots:
  void inhibit();
  void uninhibit();

private slots:
  void onPlaybackStateChanged();

private:
  PlaybackController *m_playbackController = nullptr;
  bool m_inhibited = false;

#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
  int m_inhibitFd = -1;
#endif
};
