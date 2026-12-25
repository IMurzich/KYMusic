#include "../src/Core/StatsStore.h"
#include "../src/Core/AppConfig.h"

#include <QFileInfo>
#include <QTemporaryDir>
#include <QVariantMap>
#include <QtTest>

class StatsStoreTest : public QObject {
  Q_OBJECT

private slots:
  void saveLoadLargeStats();
  void migratesLegacyStatsFromConfig();
};

void StatsStoreTest::saveLoadLargeStats() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  StatsStore::setTestFilePath(dir.filePath(QStringLiteral("stats.json")));

  SavedStats stats;
  stats.valid = true;
  stats.totalPlays = 9000;
  stats.totalPlayTimeMs = qint64(9000) * 180000;
  stats.firstRecordedDate = QStringLiteral("13.12.2026");

  for (int i = 0; i < 9000; ++i) {
    const QString id = QStringLiteral("track-%1").arg(i);
    QVariantMap track;
    track.insert(QStringLiteral("id"), id);
    track.insert(QStringLiteral("title"),
                 QStringLiteral("Длинное название трека номер %1 с кириллицей").arg(i));
    track.insert(QStringLiteral("artist"), QStringLiteral("Исполнитель %1").arg(i));
    track.insert(QStringLiteral("coverUri"),
                 QStringLiteral("avatars.yandex.net/get-music-content/123456/abcdef%1/%%").arg(i));
    track.insert(QStringLiteral("plays"), i + 1);
    stats.tracks.insert(id, track);
  }

  StatsStore::save(stats);
  QVERIFY(QFileInfo(StatsStore::filePath()).size() > 1500 * 1024);

  const SavedStats loaded = StatsStore::load();
  QVERIFY(loaded.valid);
  QCOMPARE(loaded.tracks.size(), 9000);
  QCOMPARE(loaded.totalPlays, 9000);
  QCOMPARE(loaded.totalPlayTimeMs, stats.totalPlayTimeMs);
  QCOMPARE(loaded.tracks.value(QStringLiteral("track-8999")).toMap().value(QStringLiteral("plays")).toInt(),
           9000);
}

void StatsStoreTest::migratesLegacyStatsFromConfig() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  AppConfig::setTestConfigPath(dir.filePath(QStringLiteral("kymusicrc")));
  StatsStore::setTestFilePath(dir.filePath(QStringLiteral("stats.json")));

  QVariantMap tracks;
  QVariantMap track;
  track.insert(QStringLiteral("title"), QStringLiteral("Старый трек"));
  track.insert(QStringLiteral("plays"), 5);
  tracks.insert(QStringLiteral("old-1"), track);
  AppConfig::write(QStringLiteral("stats/tracks"), tracks);
  AppConfig::write(QStringLiteral("stats/totalPlays"), 5);
  AppConfig::write(QStringLiteral("stats/totalTime"), qint64(900000));
  AppConfig::write(QStringLiteral("stats/firstDate"), QStringLiteral("01.12.2026"));

  QVERIFY(!QFileInfo::exists(StatsStore::filePath()));
  const SavedStats loaded = StatsStore::load();
  QVERIFY(loaded.valid);
  QCOMPARE(loaded.totalPlays, 5);
  QCOMPARE(loaded.tracks.value(QStringLiteral("old-1")).toMap().value(QStringLiteral("title")).toString(),
           QStringLiteral("Старый трек"));
  QVERIFY(QFileInfo::exists(StatsStore::filePath()));
  QVERIFY(!AppConfig::hasKey(QStringLiteral("stats/tracks")));
}

QTEST_GUILESS_MAIN(StatsStoreTest)

#include "tst_stats_store.moc"
