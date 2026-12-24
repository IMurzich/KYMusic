#include "StationStateStore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>

namespace {

constexpr auto kStationKey = "stations/last";
constexpr auto kPlaybackKey = "stations/lastPlayback";
constexpr auto kSaveEnabledKey = "stations/saveEnabled";

QJsonObject artistToJson(const Artist &artist) {
  QJsonObject object;
  object.insert(QStringLiteral("id"), artist.id);
  object.insert(QStringLiteral("name"), artist.name);
  object.insert(QStringLiteral("coverUri"), artist.coverUri);
  return object;
}

Artist artistFromJson(const QJsonObject &object) {
  Artist artist;
  artist.id = object.value(QStringLiteral("id")).toString();
  artist.name = object.value(QStringLiteral("name")).toString();
  artist.coverUri = object.value(QStringLiteral("coverUri")).toString();
  return artist;
}

QJsonObject albumToJson(const Album &album) {
  QJsonObject object;
  object.insert(QStringLiteral("id"), album.id);
  object.insert(QStringLiteral("title"), album.title);
  object.insert(QStringLiteral("coverUri"), album.coverUri);
  object.insert(QStringLiteral("year"), album.year);
  object.insert(QStringLiteral("type"), album.type);
  return object;
}

Album albumFromJson(const QJsonObject &object) {
  Album album;
  album.id = object.value(QStringLiteral("id")).toString();
  album.title = object.value(QStringLiteral("title")).toString();
  album.coverUri = object.value(QStringLiteral("coverUri")).toString();
  album.year = object.value(QStringLiteral("year")).toInt();
  album.type = object.value(QStringLiteral("type")).toString();
  return album;
}

// URL потока не сохраняем: он истекает и всё равно запрашивается заново.
QJsonObject trackToJson(const Track &track) {
  QJsonObject object;
  object.insert(QStringLiteral("id"), track.id);
  object.insert(QStringLiteral("title"), track.title);
  object.insert(QStringLiteral("coverUri"), track.coverUri);
  object.insert(QStringLiteral("durationMs"), track.durationMs);
  object.insert(QStringLiteral("liked"), track.liked);
  object.insert(QStringLiteral("disliked"), track.disliked);
  object.insert(QStringLiteral("available"), track.available);

  QJsonArray artists;
  for (const Artist &artist : track.artists) {
    artists.append(artistToJson(artist));
  }
  object.insert(QStringLiteral("artists"), artists);

  QJsonArray albums;
  for (const Album &album : track.albums) {
    albums.append(albumToJson(album));
  }
  object.insert(QStringLiteral("albums"), albums);

  return object;
}

Track trackFromJson(const QJsonObject &object) {
  Track track;
  track.id = object.value(QStringLiteral("id")).toString().trimmed();
  if (track.id.isEmpty()) return {};

  track.title = object.value(QStringLiteral("title")).toString();
  track.coverUri = object.value(QStringLiteral("coverUri")).toString();
  track.durationMs = object.value(QStringLiteral("durationMs")).toInt();
  track.liked = object.value(QStringLiteral("liked")).toBool(false);
  track.disliked = object.value(QStringLiteral("disliked")).toBool(false);
  track.available = object.value(QStringLiteral("available")).toBool(true);

  const QJsonArray artists = object.value(QStringLiteral("artists")).toArray();
  for (const QJsonValue &value : artists) {
    if (!value.isObject()) continue;
    const Artist artist = artistFromJson(value.toObject());
    if (!artist.id.isEmpty() || !artist.name.isEmpty()) track.artists.append(artist);
  }

  const QJsonArray albums = object.value(QStringLiteral("albums")).toArray();
  for (const QJsonValue &value : albums) {
    if (!value.isObject()) continue;
    const Album album = albumFromJson(value.toObject());
    if (!album.id.isEmpty() || !album.title.isEmpty()) track.albums.append(album);
  }

  return track;
}

QList<Track> tracksFromJson(const QJsonValue &value) {
  QList<Track> tracks;
  if (!value.isArray()) return tracks;

  const QJsonArray array = value.toArray();
  for (const QJsonValue &item : array) {
    if (!item.isObject()) continue;
    const Track track = trackFromJson(item.toObject());
    if (!track.id.isEmpty()) tracks.append(track);
  }
  return tracks;
}

QJsonArray tracksToJson(const QList<Track> &tracks) {
  QJsonArray array;
  for (const Track &track : tracks) {
    if (track.id.isEmpty()) continue;
    array.append(trackToJson(track));
  }
  return array;
}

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
  object.insert(QStringLiteral("queue"), tracksToJson(state.queue));
  object.insert(QStringLiteral("originalQueue"),
                tracksToJson(state.originalQueue.isEmpty() ? state.queue : state.originalQueue));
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
  state.queue = tracksFromJson(object.value(QStringLiteral("queue")));
  state.originalQueue = tracksFromJson(object.value(QStringLiteral("originalQueue")));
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
