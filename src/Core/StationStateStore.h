#pragma once

#include "../Models/Track.h"

#include <QJsonObject>
#include <QList>
#include <KConfigGroup>
#include <QString>

// Сохранённое состояние активной станции или волны по треку.
// Позиция хранится отдельно от очереди, чтобы не перезаписывать большой
// JSON при каждом периодическом сохранении воспроизведения.
struct SavedStationState {
  bool valid = false;
  QString accountUid;
  bool trackWave = false;
  QString type;
  QString tag;
  QString title;
  QString seedTrackId;

  QList<Track> queue;
  QList<Track> originalQueue;
  int currentIndex = -1;
  int repeatMode = 0;
  bool shuffleEnabled = false;

  QString currentTrackId;
  qint64 positionMs = 0;
};

// Хранилище последней станции в KConfig (группа stations). Формат
// версионирован, при чтении проверяются обязательные поля; повреждённые
// данные считаются отсутствующими.
class StationStateStore {
public:
  static SavedStationState load(const KConfigGroup &group);
  static void save(KConfigGroup &group, const SavedStationState &state);
  static void savePlayback(KConfigGroup &group, const QString &trackId, qint64 positionMs);
  static void clear(KConfigGroup &group);

  static QJsonObject toJson(const SavedStationState &state);
  static SavedStationState fromJson(const QJsonObject &object);

  // Флаг общий для сохранения станции и сессии «Моей волны»:
  // по умолчанию включён.
  static bool isSaveEnabled(const KConfigGroup &group);
  static void setSaveEnabled(KConfigGroup &group, bool enabled);

private:
  static constexpr int kVersion = 1;
};
