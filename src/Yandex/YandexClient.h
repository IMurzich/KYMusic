#pragma once

#include "../Models/Account.h"
#include "../Models/Track.h"
#include "Catalog/SearchResult.h"

#include <QJsonObject>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

class YandexClient : public QObject {
  Q_OBJECT

public:
  explicit YandexClient(QObject *parent = nullptr);

  void setToken(const QString &token);
  bool hasToken() const;

  QNetworkReply *get(const QString &path);
  QNetworkReply *post(const QString &path, const QJsonObject &body);
  QNetworkReply *postForm(const QString &path, const QUrlQuery &body);

  QNetworkRequest createRequest(const QString &path) const;

  // Приводит путь или абсолютный URL из ответа API к относительному пути
  // API. Разрешены только пути от "/" и https-URL на api.music.yandex.net;
  // для всего остального возвращается пустая строка. Используется там, где
  // адрес приходит из сетевого ответа (downloadInfoUrl, downloadUrl текстов).
  static QString normalizeApiPath(const QString &pathOrUrl);

  // Внешний URL из ответа API (например, downloadInfoUrl): только https и
  // домены Яндекса. На такие запросы OAuth-токен не отправляется.
  static bool isTrustedExternalUrl(const QUrl &url);
  QNetworkRequest createExternalRequest(const QUrl &url) const;
  QNetworkReply *getExternal(const QUrl &url);

  void getAccountStatus();
  void search(const QString &query, int page = 0);
  void searchSuggest(const QString &part);
  void getTracks(const QStringList &trackIds);

  // Отправляет факт прослушивания трека на сервер
  // (POST /play-audio). Сервер сам добавляет трек
  // в «Недавно прослушаны» и учитывает в рекомендациях.
  //
  // Параметры:
  // track-id, album-id, uid, from, from-cache,
  // play-id, timestamp, client-now,
  // track-length-seconds, total-played-seconds,
  // end-position-seconds.
  void reportPlayback(const QString &trackId,
                      const QString &albumId,
                      const QString &uid,
                      int trackLengthSeconds,
                      int playedSeconds,
                      int endPositionSeconds);

signals:
  void requestError(const QString &message);
  void accountReceived(const Account &account);
  void searchReceived(const SearchResults &results);
  void searchSuggestionsReceived(const QStringList &suggestions, const QString &best);
  void tracksReceived(const QList<Track> &tracks);

  // true — сервер принял факт прослушивания.
  void playbackReported(bool ok);

private:
  QNetworkAccessManager m_networkManager;
  QString m_token;
  QPointer<QNetworkReply> m_searchReply;
  QPointer<QNetworkReply> m_suggestReply;
  QPointer<QNetworkReply> m_tracksReply;
};