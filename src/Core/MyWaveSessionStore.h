#pragma once

#include "../Models/Track.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <KConfigGroup>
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

// Хранилище последней сессии «Моей волны» в KConfig (группа mywave). Формат
// версионирован, при чтении проверяются обязательные поля;
// повреждённые данные считаются отсутствующими. Позиция хранится
// отдельным ключом, чтобы её можно было обновлять чаще списка.
class MyWaveSessionStore {
public:
  static SavedMyWaveSession load(const KConfigGroup &group);
  static void save(KConfigGroup &group, const SavedMyWaveSession &state);
  static void savePlayback(KConfigGroup &group, const QString &trackId, qint64 positionMs);
  static void clear(KConfigGroup &group);

  static QJsonObject toJson(const SavedMyWaveSession &state);
  static SavedMyWaveSession fromJson(const QJsonObject &object);

private:
  static constexpr int kVersion = 1;
};
