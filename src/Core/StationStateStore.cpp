#include "StationStateStore.h"

#include "TrackStateCodec.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

namespace {

constexpr auto kStationKey = "stations/last";
constexpr auto kPlaybackKey = "stations/lastPlayback";
constexpr auto kSaveEnabledKey = "stations/saveEnabled";

bool isValidState(const SavedStationState &state) {
  if (state.accountUid.trimmed().isEmpty()) return false;
  if (state.trackWave) {
    if (state.seedTrackId.trimmed().isEmpty()) return false;
  } else {
    if (state.type.trimmed().isEmpty() || state.tag.trimmed().isEmpty()) return false;
  }
  if (state.queue.isEmpty()) return false;
  if (state.currentIndex < 0 || state.currentIndex >= state.queue.size()) return false;
  if (state.repeatMode < 0 || state.repeatMode > 2) return false;
  return true;
}

} // namespace

QJsonObject StationStateStore::toJson(const SavedStationState &state) {
  QJsonObject object;
  object.insert(QStringLiteral("version"), kVersion);
  object.insert(QStringLiteral("accountUid"), state.accountUid);
  object.insert(QStringLiteral("trackWave"), state.trackWave);
  object.insert(QStringLiteral("type"), state.type);
  object.insert(QStringLiteral("tag"), state.tag);
  object.insert(QStringLiteral("title"), state.title);
  object.insert(QStringLiteral("seedTrackId"), state.seedTrackId);
  object.insert(QStringLiteral("currentIndex"), state.currentIndex);
  object.insert(QStringLiteral("repeatMode"), state.repeatMode);
  object.insert(QStringLiteral("shuffleEnabled"), state.shuffleEnabled);
  object.insert(QStringLiteral("queue"), TrackStateCodec::tracksToJson(state.queue));
  object.insert(
      QStringLiteral("originalQueue"),
      TrackStateCodec::tracksToJson(state.originalQueue.isEmpty() ? state.queue
                                                                  : state.originalQueue));
  return object;
}

SavedStationState StationStateStore::fromJson(const QJsonObject &object) {
  SavedStationState state;

  if (object.value(QStringLiteral("version")).toInt() != kVersion) return state;

  state.accountUid = object.value(QStringLiteral("accountUid")).toString().trimmed();
  state.trackWave = object.value(QStringLiteral("trackWave")).toBool(false);
  state.type = object.value(QStringLiteral("type")).toString().trimmed();
  state.tag = object.value(QStringLiteral("tag")).toString().trimmed();
  state.title = object.value(QStringLiteral("title")).toString();
  state.seedTrackId = object.value(QStringLiteral("seedTrackId")).toString().trimmed();
  state.currentIndex = object.value(QStringLiteral("currentIndex")).toInt(-1);
  state.repeatMode = object.value(QStringLiteral("repeatMode")).toInt(0);
  state.shuffleEnabled = object.value(QStringLiteral("shuffleEnabled")).toBool(false);
  state.queue = TrackStateCodec::tracksFromJson(object.value(QStringLiteral("queue")));
  state.originalQueue =
      TrackStateCodec::tracksFromJson(object.value(QStringLiteral("originalQueue")));
  if (state.originalQueue.isEmpty()) state.originalQueue = state.queue;

  if (!isValidState(state)) return {};

  state.currentTrackId = state.queue.at(state.currentIndex).id;
  state.valid = true;
  return state;
}

SavedStationState StationStateStore::load(QSettings &settings) {
  const QString raw = settings.value(QString::fromLatin1(kStationKey)).toString();
  if (raw.isEmpty()) return {};

  QJsonParseError parseError;
  const QJsonDocument document = QJsonDocument::fromJson(raw.toUtf8(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) return {};

  SavedStationState state = fromJson(document.object());
  if (!state.valid) return state;

  const QString playbackRaw = settings.value(QString::fromLatin1(kPlaybackKey)).toString();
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
          if (state.queue.at(i).id == trackId) {
            state.currentIndex = i;
            state.currentTrackId = trackId;
            const int durationMs = state.queue.at(i).durationMs;
            state.positionMs =
                (durationMs > 0 && positionMs >= durationMs) ? 0 : positionMs;
            break;
          }
        }
      }
    }
  }

  return state;
}

void StationStateStore::save(QSettings &settings, const SavedStationState &state) {
  if (!isValidState(state)) return;

  const QString json =
      QString::fromUtf8(QJsonDocument(toJson(state)).toJson(QJsonDocument::Compact));
  const QString key = QString::fromLatin1(kStationKey);

  if (settings.value(key).toString() != json) {
    settings.setValue(key, json);
    settings.sync();
  }
}

void StationStateStore::savePlayback(QSettings &settings, const QString &trackId,
                                     qint64 positionMs) {
  if (trackId.trimmed().isEmpty()) return;

  QJsonObject object;
  object.insert(QStringLiteral("trackId"), trackId);
  object.insert(QStringLiteral("positionMs"), qMax<qint64>(0, positionMs));

  const QString json =
      QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
  const QString key = QString::fromLatin1(kPlaybackKey);

  if (settings.value(key).toString() != json) {
    settings.setValue(key, json);
    settings.sync();
  }
}

void StationStateStore::clear(QSettings &settings) {
  const QString stationKey = QString::fromLatin1(kStationKey);
  const QString playbackKey = QString::fromLatin1(kPlaybackKey);

  if (!settings.value(stationKey).isValid() && !settings.value(playbackKey).isValid()) return;

  settings.remove(stationKey);
  settings.remove(playbackKey);
  settings.sync();
}

bool StationStateStore::isSaveEnabled(QSettings &settings) {
  return settings.value(QString::fromLatin1(kSaveEnabledKey), true).toBool();
}

void StationStateStore::setSaveEnabled(QSettings &settings, bool enabled) {
  settings.setValue(QString::fromLatin1(kSaveEnabledKey), enabled);
  settings.sync();
}
