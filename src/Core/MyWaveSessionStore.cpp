#include "MyWaveSessionStore.h"

#include "TrackStateCodec.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSet>

namespace {

constexpr auto kSessionKey = "last";
constexpr auto kPlaybackKey = "lastPlayback";

bool isValidState(const SavedMyWaveSession &state) {
  if (state.accountUid.trimmed().isEmpty()) return false;
  if (state.tracks.isEmpty()) return false;

  if (state.queueActive) {
    if (state.queue.isEmpty()) return false;
    if (state.currentIndex < 0 || state.currentIndex >= state.queue.size()) return false;
    if (state.repeatMode < 0 || state.repeatMode > 2) return false;
  }

  return true;
}

QJsonObject batchesToJson(const QHash<QString, QString> &batches,
                          const QSet<QString> &knownTrackIds) {
  QJsonObject object;

  for (auto it = batches.constBegin(); it != batches.constEnd(); ++it) {
    const QString trackId = it.key().trimmed();
    const QString batchId = it.value().trimmed();
    if (trackId.isEmpty() || batchId.isEmpty()) continue;
    if (!knownTrackIds.contains(trackId)) continue;
    object.insert(trackId, batchId);
  }

  return object;
}

QHash<QString, QString> batchesFromJson(const QJsonObject &object,
                                        const QSet<QString> &knownTrackIds) {
  QHash<QString, QString> batches;

  for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
    const QString trackId = it.key().trimmed();
    const QString batchId = it.value().toString().trimmed();
    if (trackId.isEmpty() || batchId.isEmpty()) continue;
    if (!knownTrackIds.contains(trackId)) continue;
    batches.insert(trackId, batchId);
  }

  return batches;
}

QJsonArray recentToJson(const QList<QString> &recentTrackIds) {
  QJsonArray array;
  QSet<QString> seen;

  for (const QString &rawId : recentTrackIds) {
    const QString id = rawId.trimmed();
    if (id.isEmpty() || seen.contains(id)) continue;
    seen.insert(id);
    array.append(id);
  }

  return array;
}

QList<QString> recentFromJson(const QJsonValue &value) {
  QList<QString> recentTrackIds;
  QSet<QString> seen;

  const QJsonArray array = value.toArray();
  for (const QJsonValue &item : array) {
    const QString id = item.toString().trimmed();
    if (id.isEmpty() || seen.contains(id)) continue;
    seen.insert(id);
    recentTrackIds.append(id);
  }

  return recentTrackIds;
}

} // namespace

QJsonObject MyWaveSessionStore::toJson(const SavedMyWaveSession &state) {
  QJsonObject object;
  object.insert(QStringLiteral("version"), kVersion);
  object.insert(QStringLiteral("accountUid"), state.accountUid);
  object.insert(QStringLiteral("tracks"), TrackStateCodec::tracksToJson(state.tracks));

  QSet<QString> knownTrackIds;
  for (const Track &track : state.tracks) {
    if (!track.id.isEmpty()) knownTrackIds.insert(track.id);
  }

  object.insert(QStringLiteral("trackBatches"), batchesToJson(state.trackBatches, knownTrackIds));
  object.insert(QStringLiteral("recentTrackIds"), recentToJson(state.recentTrackIds));
  object.insert(QStringLiteral("queueActive"), state.queueActive);

  if (state.queueActive) {
    object.insert(QStringLiteral("queue"), TrackStateCodec::tracksToJson(state.queue));
    object.insert(QStringLiteral("originalQueue"),
                  TrackStateCodec::tracksToJson(state.originalQueue.isEmpty() ? state.queue
                                                                               : state.originalQueue));
    object.insert(QStringLiteral("currentIndex"), state.currentIndex);
    object.insert(QStringLiteral("repeatMode"), state.repeatMode);
    object.insert(QStringLiteral("shuffleEnabled"), state.shuffleEnabled);
  }

  return object;
}

SavedMyWaveSession MyWaveSessionStore::fromJson(const QJsonObject &object) {
  SavedMyWaveSession state;

  if (object.value(QStringLiteral("version")).toInt() != kVersion) return state;

  state.accountUid = object.value(QStringLiteral("accountUid")).toString().trimmed();
  state.tracks = TrackStateCodec::tracksFromJson(object.value(QStringLiteral("tracks")));
  if (state.accountUid.isEmpty() || state.tracks.isEmpty()) return state;

  QSet<QString> knownTrackIds;
  for (const Track &track : state.tracks) {
    if (!track.id.isEmpty()) knownTrackIds.insert(track.id);
  }

  state.trackBatches =
      batchesFromJson(object.value(QStringLiteral("trackBatches")).toObject(), knownTrackIds);
  state.recentTrackIds = recentFromJson(object.value(QStringLiteral("recentTrackIds")));
  state.queueActive = object.value(QStringLiteral("queueActive")).toBool(false);

  if (state.queueActive) {
    state.queue = TrackStateCodec::tracksFromJson(object.value(QStringLiteral("queue")));
    state.originalQueue =
        TrackStateCodec::tracksFromJson(object.value(QStringLiteral("originalQueue")));
    if (state.originalQueue.isEmpty()) state.originalQueue = state.queue;

    state.currentIndex = object.value(QStringLiteral("currentIndex")).toInt(-1);
    state.repeatMode = object.value(QStringLiteral("repeatMode")).toInt(0);
    state.shuffleEnabled = object.value(QStringLiteral("shuffleEnabled")).toBool(false);

    // Повреждённую или устаревшую очередь не восстанавливаем, но сам
    // список волны сохраняем: его можно открыть и продолжить.
    if (state.queue.isEmpty() || state.currentIndex < 0 ||
        state.currentIndex >= state.queue.size() || state.repeatMode < 0 ||
        state.repeatMode > 2) {
      state.queueActive = false;
      state.queue.clear();
      state.originalQueue.clear();
      state.currentIndex = -1;
      state.repeatMode = 0;
      state.shuffleEnabled = false;
    } else {
      state.currentTrackId = state.queue.at(state.currentIndex).id;
    }
  }

  if (!isValidState(state)) return {};

  state.valid = true;
  return state;
}

SavedMyWaveSession MyWaveSessionStore::load(const KConfigGroup &settings) {
  const QString raw = settings.readEntry(QString::fromLatin1(kSessionKey), QString());
  if (raw.isEmpty()) return {};

  QJsonParseError parseError;
  const QJsonDocument document = QJsonDocument::fromJson(raw.toUtf8(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) return {};

  SavedMyWaveSession state = fromJson(document.object());
  if (!state.valid || !state.queueActive) return state;

  const QString playbackRaw =
      settings.readEntry(QString::fromLatin1(kPlaybackKey), QString());
  if (!playbackRaw.isEmpty()) {
    QJsonParseError playbackError;
    const QJsonDocument playbackDocument =
        QJsonDocument::fromJson(playbackRaw.toUtf8(), &playbackError);

    if (playbackError.error == QJsonParseError::NoError && playbackDocument.isObject()) {
      const QJsonObject object = playbackDocument.object();
      const QString trackId = object.value(QStringLiteral("trackId")).toString().trimmed();
      const qint64 positionMs =
          qMax<qint64>(0, object.value(QStringLiteral("positionMs")).toInteger());

      if (!trackId.isEmpty()) {
        for (int i = 0; i < state.queue.size(); ++i) {
          if (state.queue.at(i).id != trackId) continue;
          state.currentIndex = i;
          state.currentTrackId = trackId;
          const int durationMs = state.queue.at(i).durationMs;
          state.positionMs = (durationMs > 0 && positionMs >= durationMs) ? 0 : positionMs;
          break;
        }
      }
    }
  }

  return state;
}

void MyWaveSessionStore::save(KConfigGroup &settings, const SavedMyWaveSession &state) {
  if (!isValidState(state)) return;

  const QString json =
      QString::fromUtf8(QJsonDocument(toJson(state)).toJson(QJsonDocument::Compact));
  const QString key = QString::fromLatin1(kSessionKey);
  bool changed = false;

  if (settings.readEntry(key, QString()) != json) {
    settings.writeEntry(key, json);
    changed = true;
  }

  // Если волна уже не активна, позиция старой очереди больше не нужна.
  const QString playbackKey = QString::fromLatin1(kPlaybackKey);
  if (!state.queueActive && settings.hasKey(playbackKey)) {
    settings.deleteEntry(playbackKey);
    changed = true;
  }

  if (changed) {
    settings.sync();
  }
}

void MyWaveSessionStore::savePlayback(KConfigGroup &settings, const QString &trackId,
                                      qint64 positionMs) {
  if (trackId.trimmed().isEmpty()) return;

  QJsonObject object;
  object.insert(QStringLiteral("trackId"), trackId.trimmed());
  object.insert(QStringLiteral("positionMs"), qMax<qint64>(0, positionMs));

  const QString json =
      QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
  const QString key = QString::fromLatin1(kPlaybackKey);

  if (settings.readEntry(key, QString()) != json) {
    settings.writeEntry(key, json);
    settings.sync();
  }
}

void MyWaveSessionStore::clear(KConfigGroup &settings) {
  const QString sessionKey = QString::fromLatin1(kSessionKey);
  const QString playbackKey = QString::fromLatin1(kPlaybackKey);

  if (!settings.hasKey(sessionKey) && !settings.hasKey(playbackKey)) return;

  settings.deleteEntry(sessionKey);
  settings.deleteEntry(playbackKey);
  settings.sync();
}
