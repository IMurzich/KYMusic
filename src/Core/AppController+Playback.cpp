#include "../Player/PlayerService.h"
#include "../Queue/QueueService.h"
#include "AppController.h"

void AppController::play() {
  m_playbackController->resume();
}

void AppController::pause() {
  m_playerService->pause();
}

void AppController::stop() {
  if (m_stationsController &&
      (m_stationsController->isStationActive() || m_stationsController->stationLoading())) {
    m_stationsController->closeStation();
    return;
  }

  clearStationState();
  m_stationSavingBlocked = true;
  m_playbackController->stop();
}

void AppController::next() {
  // Пропуск текущего трека станции (если играет станция) — фидбек ротора.
  const bool stationActive = m_playbackController->queueService()->sourceType() == "station" &&
                             m_stationsController->isStationActive();
  if (stationActive) {
    m_stationsController->reportStationSkip();
  }

  // В «Моей волне» пропуск только сообщает ротору о skip: играет
  // следующий трек уже загруженной партии, список не пересобирается.
  const bool myWaveActive = m_personalController->skipMyWaveTrack();

  if (!m_playbackController->next()) {
    // Очередь волны закончилась — добираем следующую партию.
    if (myWaveActive) {
      m_personalController->handleMyWavePlaybackFinished();
      return;
    }

    // Последний трек станции: как и при естественном окончании, просим
    // ротор отдать следующую партию; текущий трек доигрывает до ответа.
    if (stationActive && m_stationsController->requestNextStationBatch()) {
      return;
    }

    emit statusChanged("Следующего трека нет");
  }
}

void AppController::previous() {
  if (!m_playbackController->previous()) {
    emit statusChanged("Предыдущего трека нет");
  }
}

void AppController::cycleRepeat() {
  m_playbackController->cycleRepeatMode();
}

void AppController::setRepeatMode(int mode) {
  if (mode < QueueService::RepeatOff || mode > QueueService::RepeatAll) {
    return;
  }

  m_playbackController->setRepeatMode(static_cast<QueueService::RepeatMode>(mode));
}

void AppController::toggleShuffle() {
  m_playbackController->toggleShuffle();
}

void AppController::setShuffle(bool enabled) {
  m_playbackController->setShuffleEnabled(enabled);
}

void AppController::seek(qint64 position) {
  m_playbackController->seek(position);
}