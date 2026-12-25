#include "../src/Core/AppConfig.h"

#include <KConfig>
#include <KConfigGroup>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>
#include <QtTest>

class AppConfigTest : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void readWriteTypes();
  void jsonMapRoundTrip();
  void nestedKeySplitsGroup();
  void migrationPreservesTypesAndExistingKeys();
  void migrationReportsEmptySource();
};

void AppConfigTest::initTestCase() {
  // Пути к kymusicrc подменяются в тестах, чтобы не трогать настоящие настройки.
}

void AppConfigTest::readWriteTypes() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  AppConfig::setTestConfigPath(dir.filePath(QStringLiteral("kymusicrc")));

  AppConfig::write(QStringLiteral("audio/volume"), 0.5);
  AppConfig::write(QStringLiteral("playback/crossfadeSeconds"), 3);
  AppConfig::write(QStringLiteral("stats/totalTime"), qint64(1234567890123LL));
  AppConfig::write(QStringLiteral("content/hideAiTracks"), true);
  AppConfig::write(QStringLiteral("search/history"), QStringList{QStringLiteral("запрос"),
                                                                 QStringLiteral("test")});
  AppConfig::write(QStringLiteral("LocalMusic/directories"),
                   QStringList{QStringLiteral("/music/one"), QStringLiteral("/music/two")});

  QCOMPARE(AppConfig::read<double>(QStringLiteral("audio/volume"), 0.0), 0.5);
  QCOMPARE(AppConfig::read<int>(QStringLiteral("playback/crossfadeSeconds"), 0), 3);
  QCOMPARE(AppConfig::read<qint64>(QStringLiteral("stats/totalTime"), 0),
           qint64(1234567890123LL));
  QCOMPARE(AppConfig::read<bool>(QStringLiteral("content/hideAiTracks"), false), true);
  QCOMPARE(AppConfig::read<QStringList>(QStringLiteral("search/history"), QStringList()),
           (QStringList{QStringLiteral("запрос"), QStringLiteral("test")}));
  QCOMPARE(AppConfig::read<QStringList>(QStringLiteral("LocalMusic/directories"), QStringList()),
           (QStringList{QStringLiteral("/music/one"), QStringLiteral("/music/two")}));
  QVERIFY(AppConfig::hasKey(QStringLiteral("audio/volume")));
  QVERIFY(!AppConfig::hasKey(QStringLiteral("audio/missing")));

  AppConfig::remove(QStringLiteral("audio/volume"));
  QVERIFY(!AppConfig::hasKey(QStringLiteral("audio/volume")));
}

void AppConfigTest::jsonMapRoundTrip() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  AppConfig::setTestConfigPath(dir.filePath(QStringLiteral("kymusicrc")));

  QVariantMap tracks;
  QVariantMap track;
  track.insert(QStringLiteral("id"), QStringLiteral("123"));
  track.insert(QStringLiteral("title"), QStringLiteral("Название, с запятой"));
  track.insert(QStringLiteral("plays"), 7);
  tracks.insert(QStringLiteral("123"), track);

  AppConfig::write(QStringLiteral("stats/tracks"), tracks);
  const QVariantMap loaded = AppConfig::readJsonMap(QStringLiteral("stats/tracks"));
  QCOMPARE(loaded.size(), 1);
  const QVariantMap loadedTrack = loaded.value(QStringLiteral("123")).toMap();
  QCOMPARE(loadedTrack.value(QStringLiteral("title")).toString(),
           QStringLiteral("Название, с запятой"));
  QCOMPARE(loadedTrack.value(QStringLiteral("plays")).toInt(), 7);
}

void AppConfigTest::nestedKeySplitsGroup() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  AppConfig::setTestConfigPath(dir.filePath(QStringLiteral("kymusicrc")));

  AppConfig::write(QStringLiteral("secrets/yandex/token"), QStringLiteral("secret-token"));
  QVERIFY(AppConfig::hasKey(QStringLiteral("secrets/yandex/token")));
  QCOMPARE(AppConfig::read<QString>(QStringLiteral("secrets/yandex/token"), QString()),
           QStringLiteral("secret-token"));

  const QByteArray blob("\x00\x01" "abc", 5);
  AppConfig::write(QStringLiteral("secrets-dpapi/yandex/token"), blob);
  QCOMPARE(AppConfig::read<QByteArray>(QStringLiteral("secrets-dpapi/yandex/token"), QByteArray()),
           blob);
}

void AppConfigTest::migrationPreservesTypesAndExistingKeys() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  const QString legacyPath = dir.filePath(QStringLiteral("legacy.ini"));
  {
    QSettings legacy(legacyPath, QSettings::IniFormat);
    legacy.setValue(QStringLiteral("audio/volume"), 0.5);
    legacy.setValue(QStringLiteral("playback/crossfadeSeconds"), 3);
    legacy.setValue(QStringLiteral("stats/totalTime"), qint64(1234567890123LL));
    legacy.setValue(QStringLiteral("content/hideAiTracks"), true);
    legacy.setValue(QStringLiteral("search/history"),
                    QStringList{QStringLiteral("запрос"), QStringLiteral("test")});
    legacy.setValue(QStringLiteral("secrets/yandex/token"), QStringLiteral("old-token"));
    QVariantMap map;
    map.insert(QStringLiteral("key"), QStringLiteral("значение, с запятой"));
    legacy.setValue(QStringLiteral("stats/tracks"), map);
    legacy.setValue(QStringLiteral("audio/quality"), QStringLiteral("old-quality"));
    legacy.sync();
  }

  const QString newPath = dir.filePath(QStringLiteral("kymusicrc"));
  KConfig target(newPath, KConfig::SimpleConfig);
  KConfigGroup audio(&target, QStringLiteral("audio"));
  audio.writeEntry(QStringLiteral("quality"), QStringLiteral("new-quality"));

  QSettings legacy(legacyPath, QSettings::IniFormat);
  const AppConfig::MigrationResult result = AppConfig::migrateLegacy(legacy, target);
  QVERIFY(target.sync());

  QCOMPARE(result.total, 8);
  QCOMPARE(result.migrated, 7);
  QCOMPARE(result.existing, 1);
  QCOMPARE(result.failed, 0);

  KConfig reread(newPath, KConfig::SimpleConfig);
  QCOMPARE(KConfigGroup(&reread, QStringLiteral("audio")).readEntry(QStringLiteral("volume"), 0.0),
           0.5);
  QCOMPARE(KConfigGroup(&reread, QStringLiteral("audio")).readEntry(QStringLiteral("quality"), QString()),
           QStringLiteral("new-quality"));
  QCOMPARE(KConfigGroup(&reread, QStringLiteral("playback"))
               .readEntry(QStringLiteral("crossfadeSeconds"), 0),
           3);
  QCOMPARE(KConfigGroup(&reread, QStringLiteral("stats")).readEntry(QStringLiteral("totalTime"), qint64(0)),
           qint64(1234567890123LL));
  QCOMPARE(KConfigGroup(&reread, QStringLiteral("content"))
               .readEntry(QStringLiteral("hideAiTracks"), false),
           true);
  QCOMPARE(KConfigGroup(&reread, QStringLiteral("search")).readEntry(QStringLiteral("history"), QStringList()),
           (QStringList{QStringLiteral("запрос"), QStringLiteral("test")}));
  QCOMPARE(KConfigGroup(&reread, QStringLiteral("secrets/yandex"))
               .readEntry(QStringLiteral("token"), QString()),
           QStringLiteral("old-token"));

  const QString tracksJson =
      KConfigGroup(&reread, QStringLiteral("stats")).readEntry(QStringLiteral("tracks"), QString());
  QVERIFY(tracksJson.contains(QStringLiteral("значение, с запятой")));
}

void AppConfigTest::migrationReportsEmptySource() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  QSettings legacy(dir.filePath(QStringLiteral("legacy.ini")), QSettings::IniFormat);
  KConfig target(dir.filePath(QStringLiteral("kymusicrc")), KConfig::SimpleConfig);
  const AppConfig::MigrationResult result = AppConfig::migrateLegacy(legacy, target);
  QCOMPARE(result.total, 0);
  QCOMPARE(result.migrated, 0);
  QCOMPARE(result.failed, 0);
}

QTEST_GUILESS_MAIN(AppConfigTest)

#include "tst_app_config.moc"
