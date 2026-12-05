#include "LyricsController.h"
#include "../Playback/PlaybackController.h"
#include "../Player/PlayerService.h"
#include "../Yandex/Catalog/TrackService.h"

LyricsController::LyricsController(TrackService *trackService,
                                   PlaybackController *playbackController,
                                   PlayerService *playerService, QObject *parent)
    : QObject(parent), m_trackService(trackService), m_playbackController(playbackController),
      m_playerService(playerService) {
  Q_ASSERT(m_trackService != nullptr);
  Q_ASSERT(m_playbackController != nullptr);
  Q_ASSERT(m_playerService != nullptr);

  connect(m_playbackController, &PlaybackController::currentTrackChanged, this, [this]() {
    m_supplementary = {};
    m_currentLyricLine = -1;
    emit lyricsChanged();
    emit currentLyricLineChanged();
    loadLyrics();
  });

  connect(m_trackService, &TrackService::supplementReceived, this,
          [this](const TrackSupplementary &supplement) {
            const Track current = m_playbackController->currentTrack();
            const QString currentId = current.id;
            // Убеждаемся, что ответ относится к текущему треку
            if (supplement.trackId != currentId &&
                !currentId.startsWith(supplement.trackId) &&
                !supplement.trackId.startsWith(currentId)) {
              return;
            }
            // Не затираем синхронизированные LRC-таймкоды обычным несинхронизированным текстом
            if (m_supplementary.hasTimedLines() && !supplement.hasTimedLines()) {
              return;
            }
            m_supplementary = supplement;
            m_currentLyricLine = -1;
            emit lyricsChanged();
            emit currentLyricLineChanged();
            updateCurrentLyricLine();
          });

  connect(m_playerService, &PlayerService::positionChanged, this,
          [this]() { updateCurrentLyricLine(); });
}

void LyricsController::loadLyrics() {
  const Track track = m_playbackController->currentTrack();
  const QString id = track.id;
  if (id.isEmpty()) return;

  // Если текст для этого трека уже есть, не сбрасываем и не перезапрашиваем
  if (m_supplementary.trackId == id && lyricsAvailable()) {
    return;
  }

  m_supplementary = {};
  m_supplementary.trackId = id;
  m_currentLyricLine = -1;
  emit lyricsChanged();
  emit currentLyricLineChanged();

  QString artist;
  if (!track.artists.isEmpty()) {
    artist = track.artists.first().name;
  }
  // Сначала подписанный LRC Яндекса, при неудаче — публичная база LRCLIB.
  m_trackService->loadSyncLyrics(id, track.title, artist, track.durationMs);
}

QString LyricsController::lyricsText() const {
  if (m_supplementary.hasTimedLines()) {
    QString result;

    for (const LyricLine &line : m_supplementary.lines)
      result += line.text + "\n";
    return result.trimmed();
  }
  return m_supplementary.fullText;
}

int LyricsController::lyricsLineCount() const {
  return m_supplementary.lines.size();
}

bool LyricsController::lyricsAvailable() const {
  return !m_supplementary.fullText.isEmpty() || !m_supplementary.lines.isEmpty();
}

int LyricsController::currentLyricLine() const {
  return m_currentLyricLine;
}

QString LyricsController::lyricLineText(int index) const {
  if (index < 0 || index >= m_supplementary.lines.size()) return {};
  return m_supplementary.lines.at(index).text;
}

qint64 LyricsController::lyricLineTimestamp(int index) const {
  if (index < 0 || index >= m_supplementary.lines.size()) return 0;
  return m_supplementary.lines.at(index).timestampMs;
}

void LyricsController::seekToLine(int index) {
  if (index < 0 || index >= m_supplementary.lines.size()) return;
  const qint64 targetMs = m_supplementary.lines.at(index).timestampMs;
  if (m_playerService != nullptr) {
    m_playerService->seek(targetMs);
  }
}

void LyricsController::updateCurrentLyricLine() {
  if (!m_supplementary.hasTimedLines()) {
    if (m_currentLyricLine != -1) {
      m_currentLyricLine = -1;
      emit currentLyricLineChanged();
    }
    return;
  }

  const qint64 pos = m_playerService->position();
  const QList<LyricLine> &lines = m_supplementary.lines;
  int index = -1;

  if (!lines.isEmpty() && pos >= lines.first().timestampMs) {
    index = 0;
    while (index < lines.size() - 1 && lines.at(index + 1).timestampMs <= pos)
      ++index;
  }

  if (index != m_currentLyricLine) {
    m_currentLyricLine = index;
    emit currentLyricLineChanged();
  }
}