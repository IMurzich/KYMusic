#include "../Playback/PlaybackController.h"
#include "../Player/PlayerService.h"
#include "../Queue/QueueService.h"
#include "../Yandex/Personal/YandexPersonal.h"
#include "PersonalController.h"

void PersonalController::connectMyWave() {
  connect(m_yandexPersonal, &YandexPersonal::myWaveReceived, this,
          [this](const QList<Track> &tracks, const QString &batchId) {
            handleMyWaveReceived(tracks, batchId);
          });

  connect(m_yandexPersonal, &YandexPersonal::errorOccurred, this, [this](const QString &message) {
    if (m_loadingMyWave) {
      m_loadingMyWave = false;
      emit loadingMyWaveChanged();
    }

    if (m_loadingMoreMyWave) {
      m_loadingMoreMyWave = false;
      emit loadingMoreMyWaveChanged();
    }

    m_waitingForMoreMyWave = false;
    emit statusChanged(message);
  });
}

void PersonalController::ensureMyWaveLoaded() {
  if (m_loadingMyWave || m_loadingMoreMyWave) {
    return;
  }

  if (m_myWaveModel->hasSourceTracks()) {
    return;
  }

  refreshMyWave();
}

void PersonalController::refreshMyWave() {
  if (m_loadingMyWave || m_loadingMoreMyWave) {
    return;
  }

  // Загрузка списка «Моей волны» не должна забирать очередь у активной
  // станции или другого источника: очередь переключится только при явном
  // запуске трека волны.
  QueueService *queue = m_playbackController->queueService();
  const bool foreignQueue = queue != nullptr &&
      queue->sourceType() != QStringLiteral("myWave") &&
      (queue->count() > 0 || !queue->sourceType().isEmpty());
  m_myWaveQueueActive = !foreignQueue;
  m_waitingForMoreMyWave = false;
  m_currentMyWaveTrackId.clear();
  m_myWaveTrackStarted = false;
  m_replaceMyWaveQueue = false;
  m_loadingMyWave = true;
  emit loadingMyWaveChanged();
  m_myWaveTrackBatches.clear();
  m_myWaveModel->clear();
  // Новая сессия волны: недавно сыгранное больше не ограничение.
  m_recentMyWaveTrackIds.clear();
  m_recentMyWaveOrder.clear();
  emit myWaveSessionChanged();

  emit statusChanged("Загрузка моей волны...");
  m_yandexPersonal->loadMyWave();
}

bool PersonalController::isMyWaveQueueActive() const {
  return m_myWaveQueueActive;
}

SavedMyWaveSession PersonalController::myWaveSessionState() const {
  SavedMyWaveSession session;

  session.tracks = m_myWaveModel->sourceTracks();
  if (session.tracks.isEmpty()) {
    return session;
  }

  QSet<QString> knownTrackIds;
  for (const Track &track : session.tracks) {
    if (!track.id.isEmpty()) knownTrackIds.insert(track.id);
  }

  for (auto it = m_myWaveTrackBatches.constBegin(); it != m_myWaveTrackBatches.constEnd(); ++it) {
    if (knownTrackIds.contains(it.key()) && !it.value().trimmed().isEmpty()) {
      session.trackBatches.insert(it.key(), it.value());
    }
  }

  session.recentTrackIds = m_recentMyWaveOrder;

  QueueService *queue = m_playbackController->queueService();
  const bool queueIsMyWave = m_myWaveQueueActive && queue != nullptr &&
      queue->sourceType() == QStringLiteral("myWave") && queue->count() > 0 &&
      queue->currentIndex() >= 0 && queue->currentIndex() < queue->count();

  if (queueIsMyWave) {
    const QueueService::State queueState = queue->state();
    session.queueActive = true;
    session.queue = queueState.tracks;
    session.originalQueue = queueState.originalTracks;
    session.currentIndex = queueState.currentIndex;
    session.repeatMode = static_cast<int>(queueState.repeatMode);
    session.shuffleEnabled = queueState.shuffleEnabled;
    session.currentTrackId = queue->currentTrack().id;
    session.positionMs = m_playbackController->playbackPositionMs();
  }

  session.valid = true;
  return session;
}

bool PersonalController::restoreMyWaveSession(const SavedMyWaveSession &session) {
  if (session.tracks.isEmpty()) {
    return false;
  }

  const bool wasLoading = m_loadingMyWave;
  const bool wasLoadingMore = m_loadingMoreMyWave;
  m_loadingMyWave = false;
  m_loadingMoreMyWave = false;
  m_waitingForMoreMyWave = false;
  m_replaceMyWaveQueue = false;
  m_myWaveTrackStarted = false;

  if (wasLoading) emit loadingMyWaveChanged();
  if (wasLoadingMore) emit loadingMoreMyWaveChanged();

  m_myWaveModel->setTracks(session.tracks);

  m_myWaveTrackBatches.clear();
  QSet<QString> knownTrackIds;
  for (const Track &track : session.tracks) {
    if (!track.id.isEmpty()) knownTrackIds.insert(track.id);
  }
  for (auto it = session.trackBatches.constBegin(); it != session.trackBatches.constEnd(); ++it) {
    if (knownTrackIds.contains(it.key()) && !it.value().trimmed().isEmpty()) {
      m_myWaveTrackBatches.insert(it.key(), it.value().trimmed());
    }
  }

  m_recentMyWaveTrackIds.clear();
  m_recentMyWaveOrder.clear();
  for (const QString &rawId : session.recentTrackIds) {
    const QString id = rawId.trimmed();
    if (id.isEmpty() || m_recentMyWaveTrackIds.contains(id)) continue;
    m_recentMyWaveTrackIds.insert(id);
    m_recentMyWaveOrder.append(id);
  }
  while (m_recentMyWaveOrder.size() > kRecentTrackLimit) {
    m_recentMyWaveTrackIds.remove(m_recentMyWaveOrder.takeFirst());
  }

  const bool canRestoreQueue = session.queueActive && !session.queue.isEmpty() &&
      session.currentIndex >= 0 && session.currentIndex < session.queue.size();

  if (canRestoreQueue) {
    QueueService::State queueState;
    queueState.tracks = session.queue;
    queueState.originalTracks =
        session.originalQueue.isEmpty() ? session.queue : session.originalQueue;
    queueState.currentIndex = session.currentIndex;
    queueState.sourceTitle = QStringLiteral("Моя волна");
    queueState.sourceType = QStringLiteral("myWave");
    queueState.repeatMode = (session.repeatMode >= 0 && session.repeatMode <= 2)
        ? static_cast<QueueService::RepeatMode>(session.repeatMode)
        : QueueService::RepeatOff;
    queueState.shuffleEnabled = session.shuffleEnabled;

    m_playbackController->restoreQueuePaused(queueState, session.positionMs);

    QueueService *queue = m_playbackController->queueService();
    m_myWaveQueueActive = queue != nullptr && queue->sourceType() == QStringLiteral("myWave") &&
        queue->currentIndex() >= 0 && queue->currentIndex() < queue->count();
    m_currentMyWaveTrackId = m_myWaveQueueActive ? queue->currentTrack().id : QString();
  } else {
    m_myWaveQueueActive = false;
    m_currentMyWaveTrackId.clear();
  }

  emit myWaveSessionChanged();
  return true;
}

void PersonalController::resetMyWaveSession() {
  const bool wasLoading = m_loadingMyWave;
  const bool wasLoadingMore = m_loadingMoreMyWave;
  m_loadingMyWave = false;
  m_loadingMoreMyWave = false;
  m_waitingForMoreMyWave = false;
  m_replaceMyWaveQueue = false;
  m_myWaveQueueActive = false;
  m_currentMyWaveTrackId.clear();
  m_myWaveTrackStarted = false;
  m_myWaveTrackBatches.clear();
  m_recentMyWaveTrackIds.clear();
  m_recentMyWaveOrder.clear();
  m_myWaveModel->clear();

  if (wasLoading) emit loadingMyWaveChanged();
  if (wasLoadingMore) emit loadingMoreMyWaveChanged();

  emit myWaveSessionChanged();
}

void PersonalController::loadMoreMyWave() {
  requestMoreMyWave(false);
}

void PersonalController::requestMoreMyWave(bool continuePlayback) {
  if (m_loadingMyWave || m_loadingMoreMyWave) {
    // Партия уже в пути. Если её попросил конец очереди, при приходе
    // треков воспроизведение нужно продолжить.
    if (continuePlayback) {
      m_waitingForMoreMyWave = true;
    }
    return;
  }

  const Track lastTrack = m_myWaveModel->lastTrack();

  if (lastTrack.id.isEmpty()) {
    emit statusChanged("Нет трека для продолжения My Wave");
    return;
  }

  m_loadingMoreMyWave = true;
  emit loadingMoreMyWaveChanged();
  m_waitingForMoreMyWave = continuePlayback;
  emit statusChanged("Загрузка следующей части моей волны...");
  m_yandexPersonal->loadMoreMyWave(lastTrack.id);
}

void PersonalController::handleMyWaveReceived(const QList<Track> &tracks, const QString &batchId) {
  const QString trimmedBatchId = batchId.trimmed();

  if (tracks.isEmpty()) {
    const bool wasLoadingMore = m_loadingMoreMyWave;
    m_loadingMyWave = false;
    m_loadingMoreMyWave = false;
    m_waitingForMoreMyWave = false;
    emit loadingMyWaveChanged();
    emit loadingMoreMyWaveChanged();

    emit statusChanged(wasLoadingMore ? "Моя волна вернула пустую следующую партию"
                                      : "Моя волна вернула пустую партию");
    emit myWaveSessionChanged();
    return;
  }

  if (!trimmedBatchId.isEmpty()) {
    for (const Track &track : tracks) {
      if (track.id.isEmpty()) continue;
      m_myWaveTrackBatches.insert(track.id, trimmedBatchId);
    }
  }

  const bool isMoreBatch = m_loadingMoreMyWave;
  m_loadingMyWave = false;
  m_loadingMoreMyWave = false;
  emit loadingMyWaveChanged();
  emit loadingMoreMyWaveChanged();

  QueueService *queue = m_playbackController->queueService();
  const bool foreignQueue = queue != nullptr &&
      queue->sourceType() != QStringLiteral("myWave") &&
      (queue->count() > 0 || !queue->sourceType().isEmpty());

  if (foreignQueue || !m_myWaveQueueActive) {
    // Список волны обновляем в модели, но чужую очередь не трогаем:
    // пользователь мог просто открыть вкладку при играющей или
    // восстановленной на паузе станции.
    if (!isMoreBatch) {
      m_myWaveModel->setTracks(tracks);
      m_myWaveQueueActive = false;
    } else {
      m_myWaveModel->appendTracks(tracks);
    }
    m_waitingForMoreMyWave = false;
    emit myWaveSessionChanged();
    return;
  }

  // Пропуск или дизлайк пересчитали последовательность: свежая партия
  // заменяет очередь целиком, чтобы слышно было уже новое.
  if (m_replaceMyWaveQueue) {
    m_replaceMyWaveQueue = false;
    m_waitingForMoreMyWave = false;
    m_myWaveQueueActive = true;

    m_myWaveModel->setTracks(tracks);
    queue->clear();
    queue->addTracks(tracks);
    queue->setSource("Моя волна", "myWave");
    emit myWaveSessionChanged();

    if (!queue->setCurrentIndex(0)) {
      emit statusChanged("Не удалось заменить очередь моей волны");
      return;
    }

    const Track firstTrack = queue->currentTrack();

    if (firstTrack.id.isEmpty()) {
      return;
    }

    m_currentMyWaveTrackId = firstTrack.id;
    m_myWaveTrackStarted = false;
    markMyWaveTrackPlayed(firstTrack.id);
    m_playbackController->playTrack(firstTrack);
    return;
  }

  if (!isMoreBatch) {
    // Текущее состояние воспроизведения должно пережить обновление списка:
    // играющая волна продолжает играть с первого нового трека, а волна на
    // паузе остаётся на паузе на первом новом треке.
    const bool wasMyWaveQueue = queue != nullptr &&
        queue->sourceType() == QStringLiteral("myWave") && queue->count() > 0;
    const PlaybackController::PlaybackState previousState = m_playbackController->state();
    const bool wasPlaying = wasMyWaveQueue &&
        (previousState == PlaybackController::Playing ||
         previousState == PlaybackController::Loading);
    const bool wasPaused =
        wasMyWaveQueue && previousState == PlaybackController::Paused;

    m_myWaveModel->setTracks(tracks);

    queue->clear();
    queue->addTracks(tracks);
    queue->setSource("Моя волна", "myWave");

    m_myWaveQueueActive = true;
    m_waitingForMoreMyWave = false;

    if (wasPaused) {
      const QueueService::State queueState = queue->state();
      m_playbackController->restoreQueuePaused(queueState, 0);

      const Track firstTrack = queue->currentTrack();
      m_currentMyWaveTrackId = firstTrack.id;
      m_myWaveTrackStarted = false;
      emit myWaveSessionChanged();
      return;
    }

    if (wasPlaying && queue->setCurrentIndex(0)) {
      const Track firstTrack = queue->currentTrack();
      if (!firstTrack.id.isEmpty()) {
        m_currentMyWaveTrackId = firstTrack.id;
        m_myWaveTrackStarted = false;
        markMyWaveTrackPlayed(firstTrack.id);
        m_playbackController->playTrack(firstTrack);
        emit myWaveSessionChanged();
        return;
      }
    }

    emit myWaveSessionChanged();
    return;
  }

  // Пришедшее сыгранное не показываем снова, но партию без ничего
  // нового принимаем как есть — иначе волна оборвалась бы.
  QList<Track> batch;

  for (const Track &track : tracks) {
    if (track.id.isEmpty()) continue;
    if (m_recentMyWaveTrackIds.contains(track.id)) continue;
    batch.append(track);
  }

  if (batch.isEmpty()) {
    batch = tracks;
  }

  const int oldCount = m_myWaveModel->count();
  m_myWaveModel->appendTracks(batch);
  appendMyWaveTracksToQueue(batch);
  emit myWaveSessionChanged();

  if (!m_waitingForMoreMyWave) {
    return;
  }

  m_waitingForMoreMyWave = false;

  queue->setSource("Моя волна", "myWave");

  if (!queue->hasNext() || queue->repeatMode() == QueueService::RepeatOne) {
    return;
  }

  queue->next();
  const Track nextTrack = queue->currentTrack();

  if (nextTrack.id.isEmpty()) {
    return;
  }

  m_currentMyWaveTrackId = nextTrack.id;
  m_myWaveTrackStarted = false;
  markMyWaveTrackPlayed(nextTrack.id);
  m_playbackController->playTrack(nextTrack);
}

void PersonalController::selectMyWaveTrack(int index) {
  const Track track = m_myWaveModel->trackAt(index);

  if (track.id.isEmpty()) {
    emit statusChanged("Некорректный трек моей волны");
    return;
  }

  if (m_myWaveQueueActive && m_myWaveTrackStarted) {
    stopCurrentMyWaveTrack("skip");
  }

  startMyWaveQueue(index);

  if (!m_myWaveQueueActive) {
    return;
  }

  markMyWaveTrackPlayed(track.id);
  emit myWaveTrackSelected(track);
  emit statusChanged(QStringLiteral("Выбран трек: %1").arg(track.title));
  m_playbackController->playTrack(track);
}

void PersonalController::startMyWaveQueue(int index) {
  QueueService *queue = m_playbackController->queueService();

  const QList<Track> tracks = m_myWaveModel->tracks();

  if (tracks.isEmpty()) {
    emit statusChanged("Моя волна пока пуста");
    return;
  }

  if (index < 0 || index >= tracks.size()) {
    emit statusChanged("Некорректный индекс трека My Wave");
    return;
  }

  queue->clear();
  queue->addTracks(tracks);
  queue->setSource("Моя волна", "myWave");

  if (!queue->setCurrentIndex(index)) {
    emit statusChanged("Не удалось выбрать трек My Wave");
    return;
  }

  m_myWaveQueueActive = true;
  m_waitingForMoreMyWave = false;
  m_currentMyWaveTrackId = queue->currentTrack().id;
  m_myWaveTrackStarted = false;
  emit myWaveSessionChanged();
}

void PersonalController::appendMyWaveTracksToQueue(const QList<Track> &tracks) {
  QueueService *queue = m_playbackController->queueService();
  const QList<Track> queuedTracks = queue->tracks();

  // TODO(#503): на больших очередях линейный поиск дубликатов становится
  // узким местом — перевести на QSet idшников.
  for (const Track &track : tracks) {
    if (track.id.isEmpty()) continue;
    if (queue->count() >= kMaxQueueTracks) break;
    bool exists = false;

    for (const Track &queuedTrack : queuedTracks) {
      if (queuedTrack.id == track.id) {
        exists = true;
        break;
      }
    }

    if (exists) continue;
    queue->addTrack(track);
  }

  queue->setSource("Моя волна", "myWave");
}

void PersonalController::handleMyWavePlaybackFinished() {
  if (!m_myWaveQueueActive) {
    return;
  }

  QueueService *queue = m_playbackController->queueService();

  if (queue != nullptr && queue->repeatMode() == QueueService::RepeatOne) {
    return;
  }

  if (queue->hasNext()) {
    queue->next();
    const Track nextTrack = queue->currentTrack();

    if (nextTrack.id.isEmpty()) {
      return;
    }

    m_currentMyWaveTrackId = nextTrack.id;
    m_myWaveTrackStarted = false;
    markMyWaveTrackPlayed(nextTrack.id);
    m_playbackController->playTrack(nextTrack);
    return;
  }

  const Track lastTrack = m_myWaveModel->lastTrack();

  if (lastTrack.id.isEmpty()) {
    m_myWaveQueueActive = false;
    emit myWaveSessionChanged();
    return;
  }

  // Если партию уже догружает прокрутка списка, requestMoreMyWave только
  // выставит флаг продолжения — по приходе треков волна заиграет дальше.
  requestMoreMyWave(true);
}

QString PersonalController::batchIdForTrack(const QString &trackId) const {
  return m_myWaveTrackBatches.value(trackId);
}

void PersonalController::reportMyWaveDislike(const QString &trackId, bool disliked) {
  if (!m_myWaveQueueActive) {
    return;
  }

  const QString id = trackId.trimmed();

  if (id.isEmpty() || id != m_currentMyWaveTrackId) {
    return;
  }

  sendMyWaveFeedback(disliked ? "dislike" : "undislike", id, 0);

  // Дизлайк пересчитывает последовательность: оставшуюся очередь
  // заменяем свежей партией, как и на пропуске.
  if (disliked && !m_loadingMyWave && !m_loadingMoreMyWave) {
    replaceMyWaveQueue(id);
  }
}

void PersonalController::deactivateMyWave() {
  const bool wasActive = m_myWaveQueueActive;
  m_myWaveQueueActive = false;
  m_waitingForMoreMyWave = false;
  m_replaceMyWaveQueue = false;
  m_currentMyWaveTrackId.clear();
  m_myWaveTrackStarted = false;

  if (wasActive) {
    emit myWaveSessionChanged();
  }
}

bool PersonalController::skipMyWaveTrack() {
  if (!m_myWaveQueueActive) {
    return false;
  }

  // «Далее» принадлежит волне только пока играет её очередь.
  QueueService *queue = m_playbackController->queueService();

  if (queue == nullptr || queue->sourceType() != QStringLiteral("myWave")) {
    return false;
  }

  // Запрос уже в пути: очередь сейчас пересобирается, лишний фидбек
  // исказил бы ответ ротора.
  if (m_loadingMyWave || m_loadingMoreMyWave) {
    return false;
  }

  // Только фидбек: очередь остаётся прежней, следующий трек берётся
  // из уже загруженной партии (обычный переход PlaybackController).
  stopCurrentMyWaveTrack("skip");
  return true;
}

void PersonalController::replaceMyWaveQueue(const QString &fromTrackId) {
  const QString id = fromTrackId.trimmed();

  if (id.isEmpty()) {
    return;
  }

  m_replaceMyWaveQueue = true;
  m_waitingForMoreMyWave = true;
  emit statusChanged("Моя волна: обновление очереди...");
  m_yandexPersonal->loadMoreMyWave(id);
}

void PersonalController::markMyWaveTrackPlayed(const QString &trackId) {
  const QString id = trackId.trimmed();

  if (id.isEmpty()) {
    return;
  }

  if (m_recentMyWaveTrackIds.contains(id)) {
    m_recentMyWaveOrder.removeAll(id);
  }

  m_recentMyWaveTrackIds.insert(id);
  m_recentMyWaveOrder.append(id);

  while (m_recentMyWaveOrder.size() > kRecentTrackLimit) {
    m_recentMyWaveTrackIds.remove(m_recentMyWaveOrder.takeFirst());
  }

  emit myWaveSessionChanged();
}

void PersonalController::stopCurrentMyWaveTrack(const QString &event) {
  if (m_currentMyWaveTrackId.isEmpty()) {
    return;
  }

  if (!m_myWaveTrackStarted) {
    m_currentMyWaveTrackId.clear();
    return;
  }

  const qint64 playedSeconds = m_playerService->position() / 1000;
  sendMyWaveFeedback(event, m_currentMyWaveTrackId, playedSeconds);
  m_currentMyWaveTrackId.clear();
  m_myWaveTrackStarted = false;
}

void PersonalController::sendMyWaveFeedback(const QString &event, const QString &trackId,
                                            qint64 totalPlayedSeconds) {
  const QString batchId = batchIdForTrack(trackId);

  if (batchId.isEmpty()) {
    return;
  }

  m_yandexPersonal->sendMyWaveFeedback(event, trackId, batchId, totalPlayedSeconds);
}