#include "SystemSleepInhibitor.h"

#include "../Playback/PlaybackController.h"

#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <unistd.h>
#elif defined(Q_OS_ANDROID)
#include <QJniEnvironment>
#include <QJniObject>
#endif

SystemSleepInhibitor::SystemSleepInhibitor(PlaybackController *playbackController, QObject *parent)
    : QObject(parent), m_playbackController(playbackController) {
  if (m_playbackController) {
    connect(m_playbackController, &PlaybackController::stateChanged, this,
            &SystemSleepInhibitor::onPlaybackStateChanged);
  }
}

SystemSleepInhibitor::~SystemSleepInhibitor() {
  uninhibit();
}

bool SystemSleepInhibitor::isInhibited() const {
  return m_inhibited;
}

void SystemSleepInhibitor::inhibit() {
  if (m_inhibited) return;

#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
  QDBusMessage msg = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.login1"),
      QStringLiteral("/org/freedesktop/login1"),
      QStringLiteral("org.freedesktop.login1.Manager"),
      QStringLiteral("Inhibit"));

  msg << QStringLiteral("sleep")
      << QStringLiteral("KYMusic")
      << QStringLiteral("Воспроизведение музыки")
      << QStringLiteral("block");

  QDBusPendingCall asyncCall = QDBusConnection::systemBus().asyncCall(msg);
  auto *watcher = new QDBusPendingCallWatcher(asyncCall, this);

  connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
    w->deleteLater();
    QDBusPendingReply<QDBusUnixFileDescriptor> reply = *w;
    if (reply.isValid()) {
      const QDBusUnixFileDescriptor descriptor = reply.value();
      if (descriptor.isValid()) {
        m_inhibitFd = ::dup(descriptor.fileDescriptor());
        m_inhibited = true;
      }
    }
  });

#elif defined(Q_OS_ANDROID)
  QJniObject::callStaticMethod<void>(
      "org/kde/kymusic/KYMusicPlaybackService",
      "acquireWakeLock",
      "()V");
  m_inhibited = true;
#endif
}

void SystemSleepInhibitor::uninhibit() {
  if (!m_inhibited) return;

#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
  if (m_inhibitFd >= 0) {
    ::close(m_inhibitFd);
    m_inhibitFd = -1;
  }
  m_inhibited = false;
#elif defined(Q_OS_ANDROID)
  QJniObject::callStaticMethod<void>(
      "org/kde/kymusic/KYMusicPlaybackService",
      "releaseWakeLock",
      "()V");
  m_inhibited = false;
#endif
}

void SystemSleepInhibitor::onPlaybackStateChanged() {
  if (!m_playbackController) return;

  if (m_playbackController->state() == PlaybackController::Playing) {
    inhibit();
  } else {
    uninhibit();
  }
}
