#include "SystemPowerWatcher.h"

#include "../Playback/PlaybackController.h"

#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
#include <QDBusConnection>
#include <QDBusMessage>
#endif

SystemPowerWatcher::SystemPowerWatcher(PlaybackController *playbackController, QObject *parent)
    : QObject(parent), m_playbackController(playbackController) {
#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
  QDBusConnection::systemBus().connect(
      QStringLiteral("org.freedesktop.login1"),
      QStringLiteral("/org/freedesktop/login1"),
      QStringLiteral("org.freedesktop.login1.Manager"),
      QStringLiteral("PrepareForSleep"),
      this,
      SLOT(onPrepareForSleep(bool)));
#endif
}

SystemPowerWatcher::~SystemPowerWatcher() {
#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
  QDBusConnection::systemBus().disconnect(
      QStringLiteral("org.freedesktop.login1"),
      QStringLiteral("/org/freedesktop/login1"),
      QStringLiteral("org.freedesktop.login1.Manager"),
      QStringLiteral("PrepareForSleep"),
      this,
      SLOT(onPrepareForSleep(bool)));
#endif
}

bool SystemPowerWatcher::isPausedBySleep() const {
  return m_pausedBySleep;
}

void SystemPowerWatcher::onPrepareForSleep(bool goingToSleep) {
  if (goingToSleep) {
    emit systemPreparingForSleep();
    if (m_playbackController &&
        m_playbackController->state() == PlaybackController::Playing) {
      m_pausedBySleep = true;
      m_playbackController->pause();
    }
  } else {
    emit systemWokeUp();
    m_pausedBySleep = false;
  }
}
