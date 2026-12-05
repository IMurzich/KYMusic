#include "SleepTimerService.h"

#include "../Playback/PlaybackController.h"
#include "../Player/PlayerService.h"

SleepTimerService::SleepTimerService(PlaybackController *playbackController,
                                     PlayerService *playerService,
                                     QObject *parent)
    : QObject(parent),
      m_playbackController(playbackController),
      m_playerService(playerService) {
  Q_ASSERT(m_playbackController != nullptr);
  Q_ASSERT(m_playerService != nullptr);

  m_tickTimer.setInterval(1000);
  connect(&m_tickTimer, &QTimer::timeout, this, &SleepTimerService::onTick);

  m_fadeTimer.setInterval(kFadeIntervalMs);
  connect(&m_fadeTimer, &QTimer::timeout, this, &SleepTimerService::onFadeTick);

  connect(m_playbackController, &PlaybackController::currentTrackChanged, this,
          &SleepTimerService::onCurrentTrackChanged);
}

SleepTimerService::~SleepTimerService() {
  stopTimer();
}

bool SleepTimerService::isActive() const {
  return m_mode != Off;
}

int SleepTimerService::remainingSeconds() const {
  return m_remainingSeconds;
}

SleepTimerService::Mode SleepTimerService::mode() const {
  return m_mode;
}

QString SleepTimerService::statusText() const {
  if (m_mode == Off) {
    return tr("Выключен");
  }
  if (m_mode == EndOfTrack) {
    return tr("До конца трека");
  }

  const int mins = m_remainingSeconds / 60;
  const int secs = m_remainingSeconds % 60;
  return tr("%1:%2").arg(mins, 2, 10, QLatin1Char('0')).arg(secs, 2, 10, QLatin1Char('0'));
}

void SleepTimerService::startTimer(int minutes) {
  if (minutes <= 0) {
    stopTimer();
    return;
  }

  if (m_fadingOut && m_playerService) {
    m_fadeTimer.stop();
    m_playerService->setVolume(m_savedVolume);
    m_fadingOut = false;
  }

  switch (minutes) {
  case 15:
    m_mode = Minutes15;
    break;
  case 30:
    m_mode = Minutes30;
    break;
  case 45:
    m_mode = Minutes45;
    break;
  case 60:
    m_mode = Minutes60;
    break;
  default:
    m_mode = CustomMinutes;
    break;
  }

  m_remainingSeconds = minutes * 60;
  m_tickTimer.start();

  emit modeChanged();
  emit activeChanged();
  emit remainingSecondsChanged();
  emit statusTextChanged();
}

void SleepTimerService::startEndOfTrackTimer() {
  if (m_fadingOut && m_playerService) {
    m_fadeTimer.stop();
    m_playerService->setVolume(m_savedVolume);
    m_fadingOut = false;
  }

  m_mode = EndOfTrack;
  m_remainingSeconds = 0;
  m_tickTimer.start();

  emit modeChanged();
  emit activeChanged();
  emit remainingSecondsChanged();
  emit statusTextChanged();
}

void SleepTimerService::stopTimer() {
  if (m_mode == Off) {
    return;
  }

  m_tickTimer.stop();
  m_fadeTimer.stop();

  if (m_fadingOut && m_playerService) {
    m_playerService->setVolume(m_savedVolume);
    m_fadingOut = false;
  }

  m_mode = Off;
  m_remainingSeconds = 0;

  emit modeChanged();
  emit activeChanged();
  emit remainingSecondsChanged();
  emit statusTextChanged();
}

void SleepTimerService::onTick() {
  if (m_mode == Off) {
    return;
  }

  if (m_mode == EndOfTrack) {
    if (m_playerService) {
      const qint64 pos = m_playerService->position();
      const qint64 dur = m_playerService->duration();
      if (dur > 0 && pos > 0) {
        const qint64 remainingMs = dur - pos;
        if (remainingMs <= kFadeDurationSeconds * 1000 && !m_fadingOut) {
          startFadeOut();
        }
      }
    }
    return;
  }

  if (m_remainingSeconds > 0) {
    --m_remainingSeconds;
    emit remainingSecondsChanged();
    emit statusTextChanged();

    if (m_remainingSeconds <= kFadeDurationSeconds && !m_fadingOut) {
      startFadeOut();
    }

    if (m_remainingSeconds <= 0) {
      finishTimer();
    }
  }
}

void SleepTimerService::startFadeOut() {
  if (m_fadingOut || !m_playerService) {
    return;
  }

  m_fadingOut = true;
  m_savedVolume = m_playerService->volume();
  if (m_savedVolume <= 0.001f) {
    m_savedVolume = 1.0f;
  }

  const int totalIntervals = (kFadeDurationSeconds * 1000) / kFadeIntervalMs;
  m_fadeStepsRemaining = qMax(1, totalIntervals);
  m_fadeTimer.start();
}

void SleepTimerService::onFadeTick() {
  if (!m_fadingOut || !m_playerService) {
    return;
  }

  --m_fadeStepsRemaining;
  const int totalIntervals = (kFadeDurationSeconds * 1000) / kFadeIntervalMs;
  const float fraction = qBound(0.0f, static_cast<float>(m_fadeStepsRemaining) / static_cast<float>(totalIntervals), 1.0f);
  m_playerService->setVolume(m_savedVolume * fraction);

  if (m_fadeStepsRemaining <= 0) {
    m_fadeTimer.stop();
  }
}

void SleepTimerService::onCurrentTrackChanged() {
  if (m_mode == EndOfTrack) {
    // Трек завершился или сменился в режиме «До конца трека»
    finishTimer();
  }
}

void SleepTimerService::finishTimer() {
  m_tickTimer.stop();
  m_fadeTimer.stop();

  if (m_playbackController) {
    m_playbackController->pause();
  }

  if (m_fadingOut && m_playerService) {
    m_playerService->setVolume(m_savedVolume);
    m_fadingOut = false;
  }

  m_mode = Off;
  m_remainingSeconds = 0;

  emit modeChanged();
  emit activeChanged();
  emit remainingSecondsChanged();
  emit statusTextChanged();
  emit timerFinished();
}
