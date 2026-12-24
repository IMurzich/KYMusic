#pragma once

#include "../Models/Track.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QSettings>
#include <QString>

// Сохранённая сессия «Моей волны»: список треков, привязка треков к
// партиям ротора для фидбека и состояние очереди, если волна была
// активным источником воспроизведения.
struct SavedMyWaveSession {
  bool valid = false;
  QString accountUid;

  QList<Track> tracks;
  QHash<QString, QString> trackBatches;
  QList<QString> recentTrackIds;

  bool queueActive = false;
  QList<Track> queue;
  QList<Track> originalQueue;
  int currentIndex = -1;
  int repeatMode = 0;
  bool shuffleEnabled = false;

  QString currentTrackId;
  qint64 positionMs = 0;
};

// Хранилище последней сессии «Моей волны» в QSettings. Формат
// версионирован, при чтении проверяются обязательные поля;
// повреждённые данные считаются отсутствующими. Позиция хранится
// отдельно от списка, чтобы не перезаписывать большой JSON при каждом
// периодическом сохранении воспроизведения.
class MyWaveSessionStore {
public:
  static SavedMyWaveSession load(QSettings &settings);
  static void save(QSettings &settings, const SavedMyWaveSession &state);
  static void savePlayback(QSettings &settings, const QString &trackId, qint64 positionMs);
  static void clear(QSettings &settings);

  static QJsonObject toJson(const SavedMyWaveSession &state);
  static SavedMyWaveSession fromJson(const QJsonObject &object);

private:
  static constexpr int kVersion = 1;
};
