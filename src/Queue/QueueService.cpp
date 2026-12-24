#include "QueueService.h"
#include <QRandomGenerator>

QueueService::QueueService(QObject *parent) : QObject(parent) {}

int QueueService::count() const {
  return m_tracks.size();
}

int QueueService::currentIndex() const {
  return m_currentIndex;
}

Track QueueService::currentTrack() const {
  if (m_currentIndex < 0 || m_currentIndex >= m_tracks.size())
    return {};
  return m_tracks.at(m_currentIndex);
}

Track QueueService::trackAt(int index) const {
  if (index < 0 || index >= m_tracks.size())
    return {};
  return m_tracks.at(index);
}

QList<Track> QueueService::tracks() const {
  return m_tracks;
}

QString QueueService::sourceTitle() const {
  return m_sourceTitle;
}

QString QueueService::sourceType() const {
  return m_sourceType;
}

void QueueService::setSource(const QString &title, const QString &type) {
  const QString trimmedTitle = title.trimmed();
  const QString trimmedType = type.trimmed();

  if (m_sourceTitle == trimmedTitle && m_sourceType == trimmedType) return;

  m_sourceTitle = trimmedTitle;
  m_sourceType = trimmedType;
  emit queueChanged();
}

void QueueService::clearSource() {
  if (m_sourceTitle.isEmpty() && m_sourceType.isEmpty()) return;

  m_sourceTitle.clear();
  m_sourceType.clear();
  emit queueChanged();
}

void QueueService::addTrack(const Track &track) {
  if (track.id.isEmpty()) return;

  m_originalTracks.append(track);
  m_tracks.append(track);

  // Новый трек дописывается в конец и при включённом shuffle: пересобирать
  // всю очередь на каждом добавлении нельзя — это сбивает текущий индекс
  // и порядок, с которым уже синхронизирована модель станции.
  if (m_currentIndex < 0) {
    m_currentIndex = 0;
    emit currentChanged();
  }

  emit queueChanged();
}

void QueueService::insertTrackNext(const Track &track) {
  if (track.id.isEmpty()) return;

  const int insertPos = (m_currentIndex >= 0 && m_currentIndex < m_tracks.size())
                            ? m_currentIndex + 1
                            : m_tracks.size();
  m_tracks.insert(insertPos, track);
  m_originalTracks.append(track);

  if (m_currentIndex < 0) {
    m_currentIndex = 0;
    emit currentChanged();
  }

  emit queueChanged();
}

void QueueService::addTracks(const QList<Track> &tracks) {
  QList<Track> validTracks;

  for (const Track &track : tracks) {
    if (!track.id.isEmpty())
      validTracks.append(track);
  }

  if (validTracks.isEmpty()) return;

  m_originalTracks = validTracks;

  if (!m_shuffleEnabled) {
    m_tracks = validTracks;

    if (m_currentIndex < 0)
      m_currentIndex = 0;
    else
      m_currentIndex = qBound(0, m_currentIndex, m_tracks.size() - 1);

  } else {
    const QString currentId = currentTrack().id;
    m_tracks = validTracks;
    rebuildShuffledQueue();
    m_currentIndex = 0;

    if (!currentId.isEmpty()) {
      for (int i = 0; i < m_tracks.size(); ++i) {
        if (m_tracks.at(i).id == currentId) {
          m_currentIndex = i;
          break;
        }
      }
    }
  }

  if (m_currentIndex < 0 && !m_tracks.isEmpty())
    m_currentIndex = 0;

  emit currentChanged();
  emit queueChanged();
}

void QueueService::removeTrack(int index) {
  if (index < 0 || index >= m_tracks.size()) return;

  const QString trackId = m_tracks.at(index).id;
  m_tracks.removeAt(index);

  for (int i = 0; i < m_originalTracks.size(); ++i) {
    if (m_originalTracks.at(i).id == trackId) {
      m_originalTracks.removeAt(i);
      break;
    }
  }

  // TODO(#107): после удаления последнего трека источник очереди не чистится
  if (m_tracks.isEmpty()) {
    m_currentIndex = -1;
    emit currentChanged();
    emit queueChanged();
    return;
  }

  if (index < m_currentIndex) {
    --m_currentIndex;
    emit currentChanged();

  } else if (index == m_currentIndex && m_currentIndex >= m_tracks.size()) {
    m_currentIndex = m_tracks.size() - 1;
    emit currentChanged();
  }

  emit queueChanged();
}

void QueueService::moveTrack(int from, int to) {
  if (from < 0 || from >= m_tracks.size() || to < 0 || to >= m_tracks.size() || from == to)
    return;

  const Track track = m_tracks.takeAt(from);
  m_tracks.insert(to, track);

  if (!m_shuffleEnabled)
    m_originalTracks = m_tracks;

  if (m_currentIndex == from) {
    m_currentIndex = to;
    emit currentChanged();

  } else if (from < m_currentIndex && to >= m_currentIndex) {
    --m_currentIndex;
    emit currentChanged();

  } else if (from > m_currentIndex && to <= m_currentIndex) {
    ++m_currentIndex;
    emit currentChanged();
  }

  emit queueChanged();
}

void QueueService::clear() {
  const bool hadQueue = !m_tracks.isEmpty() || !m_originalTracks.isEmpty() || m_currentIndex != -1;
  m_tracks.clear();
  m_originalTracks.clear();
  m_currentIndex = -1;

  if (hadQueue) {
    emit currentChanged();
    emit queueChanged();
  }
}

bool QueueService::setCurrentIndex(int index) {
  if (index < 0 || index >= m_tracks.size()) return false;

  if (m_currentIndex == index) return true;

  m_currentIndex = index;
  emit currentChanged();
  return true;
}

bool QueueService::next() {
  if (!hasNext()) return false;

  ++m_currentIndex;
  emit currentChanged();
  return true;
}

bool QueueService::previous() {
  if (!hasPrevious()) return false;

  --m_currentIndex;
  emit currentChanged();
  return true;
}

bool QueueService::hasNext() const {
  return m_currentIndex >= 0 && m_currentIndex + 1 < m_tracks.size();
}

bool QueueService::hasPrevious() const {
  return m_currentIndex > 0 && m_currentIndex < m_tracks.size();
}

QueueService::RepeatMode QueueService::repeatMode() const {
  return m_repeatMode;
}

void QueueService::setRepeatMode(RepeatMode mode) {
  if (m_repeatMode == mode) return;

  m_repeatMode = mode;
  emit repeatModeChanged();
}

void QueueService::cycleRepeatMode() {
  switch (m_repeatMode) {
  case RepeatOff:
    setRepeatMode(RepeatAll);
    break;
  case RepeatAll:
    setRepeatMode(RepeatOne);
    break;
  case RepeatOne:
    setRepeatMode(RepeatOff);
    break;
  }
}

bool QueueService::shuffleEnabled() const {
  return m_shuffleEnabled;
}

void QueueService::setShuffleEnabled(bool enabled) {
  if (m_shuffleEnabled == enabled) return;

  const QString currentId = currentTrack().id;

  if (enabled) {
    m_originalTracks = m_tracks;
    m_shuffleEnabled = true;
    rebuildShuffledQueue();

  } else {
    m_shuffleEnabled = false;
    m_tracks = m_originalTracks;
  }

  m_currentIndex = -1;

  if (!currentId.isEmpty()) {
    for (int i = 0; i < m_tracks.size(); ++i) {
      if (m_tracks.at(i).id == currentId) {
        m_currentIndex = i;
        break;
      }
    }
  }

  if (m_currentIndex < 0 && !m_tracks.isEmpty())
    m_currentIndex = 0;

  emit shuffleChanged();
  emit currentChanged();
  emit queueChanged();
}

void QueueService::toggleShuffle() {
  setShuffleEnabled(!m_shuffleEnabled);
}

QueueService::State QueueService::state() const {
  State state;
  state.tracks = m_tracks;
  state.originalTracks = m_originalTracks;
  state.currentIndex = m_currentIndex;
  state.sourceTitle = m_sourceTitle;
  state.sourceType = m_sourceType;
  state.repeatMode = m_repeatMode;
  state.shuffleEnabled = m_shuffleEnabled;
  return state;
}

void QueueService::restoreState(const State &state) {
  QList<Track> tracks;
  tracks.reserve(state.tracks.size());
  for (const Track &track : state.tracks) {
    if (!track.id.isEmpty()) tracks.append(track);
  }

  QList<Track> originalTracks;
  originalTracks.reserve(state.originalTracks.size());
  for (const Track &track : state.originalTracks) {
    if (!track.id.isEmpty()) originalTracks.append(track);
  }
  if (originalTracks.isEmpty()) originalTracks = tracks;

  const RepeatMode repeatMode =
      (state.repeatMode >= RepeatOff && state.repeatMode <= RepeatAll)
          ? static_cast<RepeatMode>(state.repeatMode)
          : RepeatOff;
  const bool shuffleEnabled = state.shuffleEnabled && !originalTracks.isEmpty();

  m_tracks = tracks;
  m_originalTracks = originalTracks;
  m_sourceTitle = state.sourceTitle.trimmed();
  m_sourceType = state.sourceType.trimmed();
  m_repeatMode = repeatMode;
  m_shuffleEnabled = shuffleEnabled;

  if (m_tracks.isEmpty()) {
    m_currentIndex = -1;
  } else if (state.currentIndex >= 0 && state.currentIndex < m_tracks.size()) {
    m_currentIndex = state.currentIndex;
  } else {
    m_currentIndex = 0;
  }

  emit currentChanged();
  emit repeatModeChanged();
  emit shuffleChanged();
  emit queueChanged();
}

void QueueService::rebuildShuffledQueue() {
  if (m_tracks.size() < 2) return;

  const QString currentId = currentTrack().id;
  QList<Track> shuffled = m_originalTracks;

  for (int i = shuffled.size() - 1; i > 0; --i) {
    const int j = QRandomGenerator::global()->bounded(i + 1);
    shuffled.swapItemsAt(i, j);
  }

  m_tracks = shuffled;

  // При включении shuffle текущий трек остаётся первым.
  if (!currentId.isEmpty()) {
    for (int i = 0; i < m_tracks.size(); ++i) {
      if (m_tracks.at(i).id == currentId) {
        m_tracks.swapItemsAt(0, i);
        break;
      }
    }
  }
}