#include "TrackStateCodec.h"

namespace TrackStateCodec {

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

QJsonArray tracksToJson(const QList<Track> &tracks) {
  QJsonArray array;
  for (const Track &track : tracks) {
    if (track.id.isEmpty()) continue;
    array.append(trackToJson(track));
  }
  return array;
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

} // namespace TrackStateCodec
