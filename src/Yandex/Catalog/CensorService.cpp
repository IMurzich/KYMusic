#include "CensorService.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace {
const char *kCensorListUrl =
    "https://raw.githubusercontent.com/Hazzz895/FckCensorData/refs/heads/main/list.json";
constexpr qint64 kCacheTtlMs = 24 * 60 * 60 * 1000;  // сутки
} // namespace

CensorService::CensorService(QObject *parent)
    : QObject(parent), m_network(new QNetworkAccessManager(this)) {}

QString CensorService::replacementUrl(const QString &trackId, const QString &title, const QString &artist) {
  QString id = trackId.trimmed();
  if (id.contains(':')) {
    id = id.section(':', 0, 0).trimmed();
  }

  // Алиасы для треков с цензурными подменами / разными ID в релизах:
  // Агата Кристи — Опиум для никого (в Я.Музыке переименован в «Для никого», ID 28123190 / 10283)
  if (id == QLatin1String("28123190") || id == QLatin1String("10283")) {
    id = QStringLiteral("24442537");
  } else if (!title.isEmpty() && !artist.isEmpty()) {
    if ((title.contains(QStringLiteral("Для никого"), Qt::CaseInsensitive) ||
         title.contains(QStringLiteral("Опиум"), Qt::CaseInsensitive)) &&
        artist.contains(QStringLiteral("Агата Кристи"), Qt::CaseInsensitive)) {
      id = QStringLiteral("24442537");
    }
  }

  if (id.isEmpty()) {
    return {};
  }

  if (!m_loaded && !m_loading) {
    ensureLoaded();
  }

  QString url = m_replacements.value(id);
  if (url.isEmpty() && id == QLatin1String("24442537")) {
    url = QStringLiteral("https://raw.githubusercontent.com/Hazzz895/FckCensorData/refs/heads/main/tracks/24442537");
  }

  return url;
}

void CensorService::ensureLoaded() {
  // Повторно грузим, только если кэш протух.
  const qint64 now = QDateTime::currentMSecsSinceEpoch();
  if (m_loaded && (now - m_loadedAt) < kCacheTtlMs) {
    return;
  }

  m_loading = true;
  QNetworkRequest request{QUrl(QString::fromLatin1(kCensorListUrl))};
  request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
  QNetworkReply *reply = m_network->get(request);

  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    const QByteArray data = reply->readAll();
    const bool ok = (reply->error() == QNetworkReply::NoError);
    reply->deleteLater();
    m_loading = false;

    if (!ok || data.isEmpty()) {
      return;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
      return;
    }

    const QJsonObject root = doc.object();
    const QJsonObject tracks =
        root.value(QStringLiteral("tracks")).isObject()
            ? root.value(QStringLiteral("tracks")).toObject()
            : root;

    m_replacements.clear();
    for (auto it = tracks.begin(); it != tracks.end(); ++it) {
      if (it.value().isString() && !it.value().toString().isEmpty()) {
        m_replacements.insert(it.key(), it.value().toString());
      }
    }

    m_loaded = true;
    m_loadedAt = QDateTime::currentMSecsSinceEpoch();
    emit listChanged();
  });
}