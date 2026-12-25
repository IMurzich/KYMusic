#include "StatsStore.h"

#include "AppConfig.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QStandardPaths>

namespace {

constexpr auto kTracksKey = "stats/tracks";
constexpr auto kArtistsKey = "stats/artists";
constexpr auto kTotalPlaysKey = "stats/totalPlays";
constexpr auto kTotalTimeKey = "stats/totalTime";
constexpr auto kDaysKey = "stats/days";
constexpr auto kFirstDateKey = "stats/firstDate";

QString g_testFilePath;

QJsonObject toJson(const SavedStats &stats) {
  QJsonObject object;
  object.insert(QStringLiteral("version"), 1);
  object.insert(QStringLiteral("tracks"), QJsonObject::fromVariantMap(stats.tracks));
  object.insert(QStringLiteral("artists"), QJsonObject::fromVariantMap(stats.artists));
  object.insert(QStringLiteral("days"), QJsonObject::fromVariantMap(stats.days));
  object.insert(QStringLiteral("totalPlays"), stats.totalPlays);
  object.insert(QStringLiteral("totalPlayTimeMs"), stats.totalPlayTimeMs);
  object.insert(QStringLiteral("firstRecordedDate"), stats.firstRecordedDate);
  return object;
}

SavedStats fromJson(const QJsonObject &object) {
  SavedStats stats;
  if (object.value(QStringLiteral("version")).toInt() != 1) return stats;

  stats.tracks = object.value(QStringLiteral("tracks")).toObject().toVariantMap();
  stats.artists = object.value(QStringLiteral("artists")).toObject().toVariantMap();
  stats.days = object.value(QStringLiteral("days")).toObject().toVariantMap();
  stats.totalPlays = object.value(QStringLiteral("totalPlays")).toInt();
  stats.totalPlayTimeMs =
      static_cast<qint64>(object.value(QStringLiteral("totalPlayTimeMs")).toDouble());
  stats.firstRecordedDate = object.value(QStringLiteral("firstRecordedDate")).toString();
  stats.valid = true;
  return stats;
}

bool hasLegacyStats() {
  return AppConfig::hasKey(QString::fromLatin1(kTracksKey)) ||
      AppConfig::hasKey(QString::fromLatin1(kArtistsKey)) ||
      AppConfig::hasKey(QString::fromLatin1(kTotalPlaysKey)) ||
      AppConfig::hasKey(QString::fromLatin1(kFirstDateKey));
}

} // namespace

QString StatsStore::filePath() {
  if (!g_testFilePath.isEmpty()) return g_testFilePath;

  const QString dataDir =
      QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
      QStringLiteral("/kymusic");
  return dataDir + QStringLiteral("/stats.json");
}

void StatsStore::setTestFilePath(const QString &path) {
  g_testFilePath = path;
}

void StatsStore::clearTestFilePath() {
  g_testFilePath.clear();
}

bool StatsStore::migrateFromConfig(SavedStats *stats) {
  if (stats == nullptr || !hasLegacyStats()) return false;

  stats->tracks = AppConfig::readJsonMap(QString::fromLatin1(kTracksKey));
  stats->artists = AppConfig::readJsonMap(QString::fromLatin1(kArtistsKey));
  stats->days = AppConfig::readJsonMap(QString::fromLatin1(kDaysKey));
  stats->totalPlays = AppConfig::read<int>(QString::fromLatin1(kTotalPlaysKey), 0);
  stats->totalPlayTimeMs = AppConfig::read<qint64>(QString::fromLatin1(kTotalTimeKey), 0);
  stats->firstRecordedDate =
      AppConfig::read<QString>(QString::fromLatin1(kFirstDateKey), QString());
  stats->valid = true;

  return true;
}

SavedStats StatsStore::load() {
  const QString path = filePath();
  QFile file(path);
  if (file.open(QIODevice::ReadOnly)) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error == QJsonParseError::NoError && document.isObject()) {
      return fromJson(document.object());
    }
    return {};
  }

  SavedStats migrated;
  if (!migrateFromConfig(&migrated)) return {};

  save(migrated);
  // Старые ключи из kymusicrc больше не нужны: иначе следующая миграция
  // перетрёт ими уже актуальный файл статистики.
  AppConfig::remove(QString::fromLatin1(kTracksKey), false);
  AppConfig::remove(QString::fromLatin1(kArtistsKey), false);
  AppConfig::remove(QString::fromLatin1(kTotalPlaysKey), false);
  AppConfig::remove(QString::fromLatin1(kTotalTimeKey), false);
  AppConfig::remove(QString::fromLatin1(kDaysKey), false);
  AppConfig::remove(QString::fromLatin1(kFirstDateKey), false);
  AppConfig::sync();

  return migrated;
}

void StatsStore::save(const SavedStats &stats) {
  const QString path = filePath();
  const QFileInfo info(path);
  QDir().mkpath(info.absolutePath());

  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;

  const QByteArray json = QJsonDocument(toJson(stats)).toJson(QJsonDocument::Compact);
  if (file.write(json) != json.size()) {
    file.cancelWriting();
    return;
  }
  file.commit();
}

void StatsStore::clear() {
  QFile::remove(filePath());
}
