#include "SearchParser.h"
#include "../Parsers.h"
#include <QJsonArray>
#include <QJsonObject>

SearchResults SearchParser::parse(const QJsonObject &object) {
  SearchResults searchResults;
  const QJsonObject resultObject = object.value("result").toObject();
  if (resultObject.isEmpty()) return searchResults;

  searchResults.query = resultObject.value("text").toString();

  const QJsonObject tracksObject = resultObject.value("tracks").toObject();
  if (!tracksObject.isEmpty()) {
    searchResults.total = tracksObject.value("total").toInt();
    searchResults.page = tracksObject.value("page").toInt();
    searchResults.perPage = tracksObject.value("perPage").toInt();
    const QJsonArray trackArray = tracksObject.value("results").toArray();
    for (const QJsonValue &trackValue : trackArray) {
      const QJsonObject trackObject = trackValue.toObject();
      searchResults.tracks.append(parseTrack(trackObject));
    }
  }

  const QJsonObject artistsObject = resultObject.value("artists").toObject();
  if (!artistsObject.isEmpty()) {
    const QJsonArray artistArray = artistsObject.value("results").toArray();
    for (const QJsonValue &artistValue : artistArray) {
      const QJsonObject artistObject = artistValue.toObject();
      searchResults.artists.append(parseArtist(artistObject));
    }
  }

  const QJsonObject albumsObject = resultObject.value("albums").toObject();
  if (!albumsObject.isEmpty()) {
    const QJsonArray albumArray = albumsObject.value("results").toArray();
    for (const QJsonValue &albumValue : albumArray) {
      const QJsonObject albumObject = albumValue.toObject();
      const Album album = parseAlbum(albumObject);
      if (album.type.contains(QStringLiteral("podcast"), Qt::CaseInsensitive) ||
          albumObject.value("isPodcast").toBool()) {
        Podcast podcast;
        podcast.id = album.id;
        podcast.title = album.title;
        podcast.coverUri = album.coverUri;
        const QJsonArray artists = albumObject.value("artists").toArray();
        if (!artists.isEmpty()) {
          podcast.description = artists.first().toObject().value("name").toString();
        }
        searchResults.podcasts.append(podcast);
      }
      searchResults.albums.append(album);
    }
  }

  const QJsonObject podcastsObject = resultObject.value("podcasts").toObject();
  if (!podcastsObject.isEmpty()) {
    const QJsonArray podcastArray = podcastsObject.value("results").toArray();
    for (const QJsonValue &podcastValue : podcastArray) {
      const QJsonObject pObj = podcastValue.toObject();
      Podcast podcast;
      podcast.id = QString::number(pObj.value("id").toInteger());
      if (podcast.id.isEmpty() || podcast.id == QStringLiteral("0")) {
        podcast.id = pObj.value("id").toString();
      }
      podcast.title = pObj.value("title").toString();
      podcast.description = pObj.value("description").toString();
      if (podcast.description.isEmpty()) {
        const QJsonArray artists = pObj.value("artists").toArray();
        if (!artists.isEmpty()) {
          podcast.description = artists.first().toObject().value("name").toString();
        }
      }
      podcast.coverUri = ::parseCoverUri(pObj);
      if (!podcast.id.isEmpty()) {
        bool duplicate = false;
        for (const Podcast &existing : searchResults.podcasts) {
          if (existing.id == podcast.id) {
            duplicate = true;
            break;
          }
        }
        if (!duplicate) {
          searchResults.podcasts.append(podcast);
        }
      }
    }
  }

  const QJsonObject playlistsObject = resultObject.value("playlists").toObject();
  if (!playlistsObject.isEmpty()) {
    const QJsonArray playlistArray = playlistsObject.value("results").toArray();
    for (const QJsonValue &playlistValue : playlistArray) {
      const QJsonObject playlistObject = playlistValue.toObject();
      PersonalPlaylist playlist;
      playlist.id = QString::number(playlistObject.value("uid").toInt());
      playlist.uid = playlist.id;
      playlist.kind = playlistObject.value("kind").toInt();
      playlist.title = playlistObject.value("title").toString();
      playlist.description = playlistObject.value("description").toString();
      playlist.coverUri = ::parseCoverUri(playlistObject);
      playlist.trackCount = playlistObject.value("trackCount").toInt();
      searchResults.playlists.append(playlist);
    }
  }
  return searchResults;
}