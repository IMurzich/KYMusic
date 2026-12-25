#include "StationsController.h"
#include "../Playback/PlaybackController.h"
#include "../Player/PlayerService.h"
#include "../Queue/QueueService.h"
#include "../Yandex/Catalog/StationService.h"

StationsController::StationsController(StationService *stationService,
                                       PlaybackController *playbackController,
                                       PlayerService *playerService, QObject *parent)
    : QObject(parent), m_stationService(stationService),
      m_playbackController(playbackController), m_playerService(playerService),
      m_tracksModel(new GenreStationModel(this)) {
  Q_ASSERT(m_stationService != nullptr);
  Q_ASSERT(m_playbackController != nullptr);
  Q_ASSERT(m_playerService != nullptr);

  // Активность станции зависит от источника очереди, поэтому её
  // привязки в QML должны обновляться вместе с очередью.
  connect(m_playbackController->queueService(), &QueueService::queueChanged, this,
          &StationsController::activeStationChanged);

  connect(m_stationService, &StationService::stationsReceived, this,
          [this](const QList<Station> &stations) {
            m_loading = false;
            emit loadingChanged();
            rebuildGroups(stations);
          });

  connect(m_stationService, &StationService::sessionStarted, this,
          [this](const QString &, const QString &, const QList<Track> &tracks) {
            if (m_restoreAwaitingSession) {
              // Восстановленная очередь уже на паузе; новую партию ротора
              // только дописываем в конец, не перезапуская воспроизведение.
              m_restoreAwaitingSession = false;
              m_stationLoading = false;
              m_stationActive = true;
              emit stationLoadingChanged();
              emit activeStationChanged();
              appendTrackBatch(tracks);
              return;
            }

            // Обновление уже активной станции в состоянии паузы не должно
            // запускать звук: новая очередь встанет на первый трек на паузе.
            const bool keepPaused = isStationActive() &&
                m_playbackController->state() == PlaybackController::Paused;

            m_stationLoading = false;
            m_stationActive = true;
            emit stationLoadingChanged();
            emit activeStationChanged();
            QueueService *queue = m_playbackController->queueService();
            queue->clear();
            queue->clearSource();
            queue->setRepeatMode(QueueService::RepeatOff);
            m_queuedTrackIds.clear();
            m_queueTokens.clear();
            m_currentStationTrackId.clear();
            m_stationTrackStarted = false;
            m_stationPlaying = keepPaused;
            m_stationNeedsResume = false;
            m_tracksModel->clear();
            appendTrackBatch(tracks);

            if (keepPaused && queue->count() > 0) {
              queue->setCurrentIndex(0);
              const Track firstTrack = queue->currentTrack();
              m_currentStationTrackId = firstTrack.id;
              m_stationTrackStarted = false;
              m_playbackController->restoreQueuePaused(queue->state(), 0);
            }
          });

  connect(m_stationService, &StationService::moreSessionTracksReceived, this,
          [this](const QString &, const QList<Track> &tracks) {
            m_stationLoading = false;
            emit stationLoadingChanged();
            appendTrackBatch(tracks);
          });

  connect(m_stationService, &StationService::errorOccurred, this,
          [this](const QString &message) {
            m_loading = false;
            m_stationLoading = false;
            m_restoreAwaitingSession = false;
            emit loadingChanged();
            emit stationLoadingChanged();
            emit activeStationChanged();
            emit statusChanged(message);
          });

  // Фидбек ротора: trackStarted / trackFinished по границам трека.
  connect(m_playerService, &PlayerService::playbackStarted, this, [this]() {
    if (!isStationActive()) return;
    if (m_currentStationTrackId.isEmpty()) return;
    if (m_stationTrackStarted) return;
    m_stationTrackStarted = true;
    m_stationService->sendStationFeedback("trackStarted", m_currentStationTrackId, 0);
  });

  connect(m_playbackController, &PlaybackController::currentTrackChanged, this, [this]() {
    if (!isStationActive()) return;
    const Track current = m_playbackController->queueService()->currentTrack();
    if (current.id.isEmpty()) return;
    if (m_currentStationTrackId == current.id) return;
    m_currentStationTrackId = current.id;
    m_stationTrackStarted = false;
  });

  connect(m_playerService, &PlayerService::playbackFinished, this, [this]() {
    if (!isStationActive()) return;
    const QString finishedId = m_currentStationTrackId;
    const bool wasStarted = m_stationTrackStarted;
    const qint64 playedSeconds = m_playerService->position() / 1000;
    if (wasStarted) {
      m_stationService->sendStationFeedback("trackFinished", finishedId, playedSeconds);
    }
    m_stationTrackStarted = false;
  });
}

bool StationsController::isStationSource() const {
  return m_playbackController->queueService()->sourceType() == "station";
}

QString StationsController::labelForType(const QString &type) {
  const QString t = type.trimmed();
  if (t == "user") return "Мои станции";
  if (t == "genre") return "Жанры";
  if (t == "editorial") return "Подборки";
  if (t == "personal") return "Персональное";
  if (t == "mood") return "Настроение";
  if (t == "mix-by-mood") return "Миксы по настроению";
  if (t == "activity") return "Активность";
  if (t == "mix-by-activity") return "Миксы по активности";
  if (t == "epoch") return "Эпохи";
  if (t == "decade") return "Десятилетия";
  if (t == "language") return "Язык";
  if (t == "local-language") return "Языки";
  if (t == "tempo") return "Темп";
  if (t == "mix-by-tempo") return "Миксы по темпу";
  if (t == "mix-by-genre") return "Миксы по жанрам";
  if (t == "mix-by-micro-genre") return "Миксы по микрожанрам";
  if (t == "micro-genre") return "Микрожанры";
  if (t == "author") return "Авторы";
  if (t == "diversity") return "Разнообразие";
  return t;
}

int StationsController::typeOrder(const QString &type) {
  const QString t = type.trimmed();
  if (t == "user") return 0;
  if (t == "genre") return 1;
  if (t == "editorial") return 2;
  if (t == "personal") return 3;
  if (t == "mood") return 4;
  if (t == "activity") return 5;
  if (t == "epoch") return 6;
  if (t == "decade") return 7;
  if (t == "language" || t == "local-language") return 8;
  if (t == "tempo") return 9;
  if (t == "mix-by-mood") return 10;
  if (t == "mix-by-genre") return 11;
  if (t == "mix-by-micro-genre") return 12;
  if (t == "mix-by-activity") return 13;
  if (t == "mix-by-tempo") return 14;
  if (t == "micro-genre") return 15;
  if (t == "author") return 16;
  if (t == "diversity") return 17;
  return 100;
}

QVariantMap StationsController::stationToMap(const Station &station) const {
  QVariantMap map;
  map.insert("type", station.type);
  map.insert("tag", station.tag);
  map.insert("title", station.name);
  map.insert("imageUrl", station.imageUrl);
  map.insert("backgroundColor", station.backgroundColor);
  return map;
}

void StationsController::rebuildGroups(const QList<Station> &stations) {
  QMap<QString, QList<Station>> byType;

  for (const Station &station : stations) {
    if (byType.contains(station.type)) {
      byType[station.type].append(station);
    } else {
      byType.insert(station.type, {station});
    }
  }

  QStringList types = byType.keys();
  std::sort(types.begin(), types.end(), [](const QString &a, const QString &b) {
    const int orderA = typeOrder(a);
    const int orderB = typeOrder(b);
    if (orderA != orderB) return orderA < orderB;
    return a < b;
  });

  QVariantList groups;

  for (const QString &type : types) {
    QVariantMap group;
    group.insert("type", type);
    group.insert("label", labelForType(type));

    QVariantList items;
    for (const Station &station : byType.value(type)) {
      items.append(stationToMap(station));
    }
    group.insert("items", items);
    groups.append(group);
  }

  m_groups = groups;
  emit groupsChanged();
}

void StationsController::loadStations() {
  if (m_loading) {
    return;
  }

  m_loading = true;
  emit loadingChanged();
  m_stationService->loadStations();
}

void StationsController::selectStation(const QString &type, const QString &tag,
                                       const QString &title) {
  emit explicitStationRequested();

  const QString stationType = type.trimmed();
  const QString stationTag = tag.trimmed();

  if (stationType.isEmpty() || stationTag.isEmpty()) {
    return;
  }

  // Повторное открытие той же станции не создаёт новую сессию ротора:
  // очередь, позиция и уже полученные треки сохраняются. Не сбрасываем
  // ожидание ответа сессии восстановления, иначе страница станции,
  // открытая до ответа, перезапишет восстановленную очередь.
  if (!m_trackWave && m_stationType == stationType && m_stationTag == stationTag) {
    if (m_stationLoading || isStationActive()) {
      return;
    }
  }

  m_restoreAwaitingSession = false;
  m_stationActive = false;
  m_stationLoading = true;
  m_stationType = stationType;
  m_stationTag = stationTag;
  m_stationTitle = title;
  m_trackWave = false;
  m_trackWaveSeedId.clear();
  m_tracksModel->clear();
  emit activeStationChanged();
  emit stationLoadingChanged();
  emit statusChanged(QStringLiteral("Запуск станции: %1").arg(title));
  m_stationService->startStationSession(stationType, stationTag);
}

void StationsController::playStation(const QString &type, const QString &tag,
                                     const QString &title) {
  emit explicitStationRequested();

  const QString stationType = type.trimmed();
  const QString stationTag = tag.trimmed();

  if (stationType.isEmpty() || stationTag.isEmpty()) {
    return;
  }

  if (!m_trackWave && m_stationType == stationType && m_stationTag == stationTag &&
      isStationActive()) {
    resumeActiveStationPlayback();
    return;
  }

  selectStation(stationType, stationTag, title);
}

void StationsController::resumeActiveStationPlayback() {
  const PlaybackController::PlaybackState state = m_playbackController->state();
  if (state == PlaybackController::Paused) {
    m_playbackController->resume();
  } else if (state == PlaybackController::Stopped || state == PlaybackController::Idle ||
             state == PlaybackController::Error) {
    m_playbackController->playQueue();
  }
}

void StationsController::recreateStation() {
  emit explicitStationRequested();

  m_restoreAwaitingSession = false;

  // Старую станцию не сбрасываем до ответа новой сессии: если запрос
  // завершится ошибкой, пользователь остаётся в согласованном состоянии
  // с прежней станцией и очередью.
  if (m_trackWave) {
    if (m_trackWaveSeedId.isEmpty()) return;

    m_stationLoading = true;
    emit stationLoadingChanged();
    emit statusChanged(QStringLiteral("Обновление волны по «%1»").arg(m_stationTitle));
    m_stationService->startTrackWaveSession(m_trackWaveSeedId);
    return;
  }

  if (m_stationType.isEmpty() || m_stationTag.isEmpty()) return;

  m_stationLoading = true;
  emit stationLoadingChanged();
  emit statusChanged(QStringLiteral("Обновление станции: %1").arg(m_stationTitle));
  m_stationService->startStationSession(m_stationType, m_stationTag);
}

void StationsController::closeStation() {
  const bool hadStation = m_stationActive || m_trackWave || !m_stationType.isEmpty() ||
                          !m_stationTag.isEmpty() || !m_stationTitle.isEmpty();
  if (!hadStation) return;

  emit stationClosing();

  m_stationService->cancelSession();

  if (isStationSource() || m_stationLoading || m_restoreAwaitingSession) {
    m_playbackController->stop();
    QueueService *queue = m_playbackController->queueService();
    queue->clear();
    queue->clearSource();
  }

  resetActiveStation();
  emit statusChanged("Станция закрыта");
}

void StationsController::startTrackWave(const QString &trackId, const QString &title) {
  emit explicitStationRequested();

  const QString id = trackId.trimmed();

  if (id.isEmpty()) {
    emit statusChanged("Некорректный трек для волны");
    return;
  }

  m_restoreAwaitingSession = false;

  // Уже играющая волна по тому же треку не пересоздаётся.
  if (m_trackWave && m_trackWaveSeedId == id) {
    if (m_stationLoading) {
      return;
    }
    if (isStationActive()) {
      resumeActiveStationPlayback();
      return;
    }
  }

  m_stationActive = false;
  m_stationLoading = true;
  m_stationType.clear();
  m_stationTag.clear();
  m_trackWave = true;
  m_trackWaveSeedId = id;
  m_stationTitle = title.trimmed();
  m_tracksModel->clear();
  emit activeStationChanged();
  emit stationLoadingChanged();
  emit statusChanged(QStringLiteral("Запуск волны по треку: %1").arg(m_stationTitle));
  m_stationService->startTrackWaveSession(id);
}

bool StationsController::restoreStation(const QString &type, const QString &tag,
                                        const QString &title, bool trackWave,
                                        const QString &seedTrackId,
                                        const QueueService::State &queueState,
                                        qint64 positionMs) {
  const QString stationType = type.trimmed();
  const QString stationTag = tag.trimmed();
  const QString seed = seedTrackId.trimmed();

  if (trackWave) {
    if (seed.isEmpty()) return false;
  } else {
    if (stationType.isEmpty() || stationTag.isEmpty()) return false;
  }
  if (queueState.tracks.isEmpty()) return false;

  m_restoreAwaitingSession = true;
  m_stationActive = true;
  m_stationPlaying = true;
  m_stationNeedsResume = false;
  m_stationLoading = false;
  m_stationTitle = title.trimmed();
  m_stationType = trackWave ? QString() : stationType;
  m_stationTag = trackWave ? QString() : stationTag;
  m_trackWave = trackWave;
  m_trackWaveSeedId = trackWave ? seed : QString();
  m_tracksModel->clear();
  m_queuedTrackIds.clear();
  m_queueTokens.clear();
  m_currentStationTrackId.clear();
  m_stationTrackStarted = false;

  QueueService::State restoredQueue = queueState;
  restoredQueue.sourceType = QStringLiteral("station");
  restoredQueue.sourceTitle = sourceLabel();
  if (restoredQueue.repeatMode == QueueService::RepeatAll) {
    // Станция не повторяет уже загруженную партию: на последнем треке
    // ротор должен выдать следующую.
    restoredQueue.repeatMode = QueueService::RepeatOff;
  }
  m_playbackController->restoreQueuePaused(restoredQueue, positionMs);

  QueueService *queue = m_playbackController->queueService();
  const QList<Track> tracks = queue->tracks();

  for (const Track &track : tracks) {
    if (track.id.isEmpty()) continue;
    if (m_trackWave && track.id == m_trackWaveSeedId) continue;
    if (m_queuedTrackIds.contains(track.id)) continue;
    m_queuedTrackIds.insert(track.id);

    const QString albumId = track.albums.isEmpty() ? QString() : track.albums.first().id;
    m_queueTokens.append(albumId.isEmpty()
                             ? track.id
                             : QStringLiteral("%1:%2").arg(track.id, albumId));
  }

  m_tracksModel->appendTracks(tracks);
  m_currentStationTrackId = queue->currentTrack().id;

  emit activeStationChanged();
  emit stationLoadingChanged();
  emit statusChanged(m_trackWave
                         ? QStringLiteral("Восстановлена волна по «%1»").arg(m_stationTitle)
                         : QStringLiteral("Восстановлена станция: %1").arg(m_stationTitle));

  if (m_trackWave) {
    m_stationService->startTrackWaveSession(m_trackWaveSeedId);
  } else {
    m_stationService->startStationSession(m_stationType, m_stationTag);
  }

  return true;
}

QString StationsController::sourceLabel() const {
  if (m_trackWave) {
    return QStringLiteral("Волна по «%1»").arg(m_stationTitle);
  }

  return QStringLiteral("Станция: %1").arg(m_stationTitle);
}

void StationsController::appendTrackBatch(const QList<Track> &tracks) {
  QueueService *queue = m_playbackController->queueService();
  QList<Track> toAdd;

  for (const Track &track : tracks) {
    if (track.id.isEmpty()) continue;
    if (m_trackWave && track.id == m_trackWaveSeedId) continue;
    if (m_queuedTrackIds.contains(track.id)) continue;
    m_queuedTrackIds.insert(track.id);

    const QString albumId =
        track.albums.isEmpty() ? QString() : track.albums.first().id;
    const QString token =
        albumId.isEmpty() ? track.id : QStringLiteral("%1:%2").arg(track.id, albumId);
    m_queueTokens.append(token);

    toAdd.append(track);
  }

  if (toAdd.isEmpty()) {
    return;
  }

  for (const Track &track : toAdd) {
    queue->addTrack(track);
  }
  queue->setSource(sourceLabel(), "station");
  m_tracksModel->appendTracks(toAdd);
  tryAdvanceStation();
}

void StationsController::tryAdvanceStation() {
  QueueService *queue = m_playbackController->queueService();

  if (!m_stationPlaying) {
    if (queue->count() <= 0) {
      return;
    }
    m_stationPlaying = true;
    m_stationNeedsResume = false;
    if (!queue->setCurrentIndex(0)) {
      m_stationPlaying = false;
      return;
    }
    const Track first = queue->currentTrack();
    if (first.id.isEmpty()) {
      m_stationPlaying = false;
      return;
    }
    m_playbackController->playTrack(first);
    emit statusChanged(m_trackWave
                           ? QStringLiteral("Играет волна по «%1»").arg(m_stationTitle)
                           : QStringLiteral("Играет станция: %1").arg(m_stationTitle));
    return;
  }

  if (!m_stationNeedsResume) {
    return;
  }

  m_stationNeedsResume = false;

  if (queue->repeatMode() == QueueService::RepeatOne) {
    return;
  }

  if (queue->hasNext()) {
    queue->next();
    const Track next = queue->currentTrack();
    if (!next.id.isEmpty()) {
      m_playbackController->playTrack(next);
    }
    return;
  }

  m_stationNeedsResume = true;
}

void StationsController::handleStationPlaylistExhausted() {
  requestMoreStationTracks(QString());
}

bool StationsController::requestNextStationBatch() {
  const QString loadingStatus = m_trackWave
                                    ? QStringLiteral("Загрузка следующей партии волны…")
                                    : QStringLiteral("Загрузка следующей партии станции…");
  return requestMoreStationTracks(loadingStatus);
}

bool StationsController::requestMoreStationTracks(const QString &loadingStatus) {
  if (!isStationActive()) {
    return false;
  }

  QueueService *queue = m_playbackController->queueService();
  if (queue != nullptr && queue->repeatMode() == QueueService::RepeatOne) {
    return false;
  }

  if (m_stationLoading) {
    m_stationNeedsResume = true;
    return true;
  }

  if (m_queueTokens.isEmpty()) {
    m_stationActive = false;
    emit activeStationChanged();
    emit statusChanged("Станция не дала треков");
    return false;
  }

  m_stationNeedsResume = true;
  m_stationLoading = true;
  emit stationLoadingChanged();
  if (!loadingStatus.isEmpty()) {
    emit statusChanged(loadingStatus);
  }
  m_stationService->loadMoreStationSession(m_queueTokens);
  return true;
}

bool StationsController::loading() const {
  return m_loading;
}

QVariantList StationsController::groups() const {
  return m_groups;
}

bool StationsController::stationLoading() const {
  return m_stationLoading;
}

QString StationsController::activeStationType() const {
  return m_stationType;
}

QString StationsController::activeStationTag() const {
  return m_stationTag;
}

QString StationsController::activeStationTitle() const {
  return m_stationTitle;
}

void StationsController::resetActiveStation() {
  m_restoreAwaitingSession = false;
  m_stationActive = false;
  m_stationPlaying = false;
  m_stationNeedsResume = false;
  m_stationLoading = false;
  m_stationType.clear();
  m_stationTag.clear();
  m_stationTitle.clear();
  m_trackWave = false;
  m_trackWaveSeedId.clear();
  m_currentStationTrackId.clear();
  m_stationTrackStarted = false;
  m_queuedTrackIds.clear();
  m_queueTokens.clear();
  m_tracksModel->clear();

  emit activeStationChanged();
  emit stationLoadingChanged();
}

bool StationsController::isStationActive() const {
  if (!m_stationActive) {
    return false;
  }

  QueueService *queue = m_playbackController->queueService();
  if (queue == nullptr || !isStationSource()) {
    return false;
  }

  return queue->count() > 0 && queue->sourceTitle() == sourceLabel();
}

bool StationsController::isTrackWave() const {
  return m_trackWave;
}

QString StationsController::trackWaveSeedId() const {
  return m_trackWaveSeedId;
}

void StationsController::reportStationSkip() {
  if (!isStationActive()) return;
  // Следующая партия уже запрошена (трек доиграл или был пропущен):
  // повторный skip исказил бы выборку ротора.
  if (m_stationLoading) return;
  const QString id = m_currentStationTrackId;
  if (id.isEmpty()) return;
  const qint64 playedSeconds = m_playerService ? m_playerService->position() / 1000 : 0;
  m_stationService->sendStationFeedback("skip", id, playedSeconds);
  // Трек уже пропущен: если он доиграет до прихода следующей партии,
  // не шлём про него ещё и trackFinished.
  m_stationTrackStarted = false;
}

void StationsController::reportStationLikeChanged(const QString &trackId, bool liked) {
  if (!isStationActive()) return;
  const QString id = trackId.trimmed();
  if (id.isEmpty()) return;
  m_stationService->sendStationFeedback(liked ? "like" : "unlike", id, 0);
}

void StationsController::reportStationDislike(const QString &trackId, bool disliked) {
  if (!isStationActive()) return;
  const QString id = trackId.trimmed();
  if (id.isEmpty()) return;
  m_stationService->sendStationFeedback(disliked ? "dislike" : "undislike", id, 0);
}

GenreStationModel *StationsController::tracksModel() const {
  return m_tracksModel;
}

void StationsController::selectStationTrack(int index) {
  if (!isStationActive()) {
    return;
  }

  QueueService *queue = m_playbackController->queueService();

  const QList<Track> tracks = m_tracksModel->tracks();

  if (index < 0 || index >= tracks.size()) {
    emit statusChanged("Некорректный индекс трека станции");
    return;
  }

  const Track track = tracks.at(index);
  if (track.id.isEmpty()) {
    return;
  }

  // Индексы модели и очереди совпадают: appendTrackBatch добавляет
  // треки в queue и модель в одном порядке. Переходим на выбранный
  // трек в существующей очереди станции, не сбрасывая её —
  // тогда «далее» идёт по трекам станции, а не мимо.
  if (!queue->setCurrentIndex(index)) {
    emit statusChanged("Не удалось выбрать трек станции");
    return;
  }

  m_stationPlaying = true;
  m_currentStationTrackId = track.id;
  m_stationTrackStarted = false;
  m_stationNeedsResume = false;

  emit statusChanged(m_trackWave ? QStringLiteral("Выбран трек волны: %1").arg(track.title)
                                 : QStringLiteral("Выбран трек станции: %1").arg(track.title));
  m_playbackController->playTrack(track);
}
