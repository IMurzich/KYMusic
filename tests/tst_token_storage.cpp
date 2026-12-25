#include "../src/Security/SecretStore.h"
#include "../src/Yandex/Auth/YandexTokenStorage.h"
#include "../src/Core/AppConfig.h"

#include <QCoreApplication>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

namespace {

constexpr auto kTokenKey = "yandex/token";
constexpr auto kLegacyKey = "token";
constexpr auto kLegacyOrganization = "my.appyamusic";
constexpr auto kLegacyTestApplication = "KYMusicTokenTestsLegacy";

QSettings legacySettings() {
  return QSettings(QString::fromLatin1(kLegacyOrganization),
                   QString::fromLatin1(kLegacyTestApplication));
}

} // namespace

// Миграция токена из прежних открытых копий и очистка всех мест хранения.
// Тест работает с временными настройками и не трогает настоящие домены.
class TokenStorageTest : public QObject {
  Q_OBJECT

private slots:
  void init();
  void saveAndLoad();
  void saveEmptyRejected();
  void migratesCurrentSettings();
  void migratesLegacySettings();
  void storageTakesPriorityOverSettings();
  void clearRemovesAllCopies();
};

void TokenStorageTest::init() {
  AppConfig::remove(QString::fromLatin1(kTokenKey));
  AppConfig::remove(QString::fromLatin1(kLegacyKey));
  AppConfig::remove(QStringLiteral("secrets/") + QString::fromLatin1(kTokenKey));

  QSettings legacy = legacySettings();
  legacy.clear();
  legacy.sync();
}

void TokenStorageTest::saveAndLoad() {
  QVERIFY(YandexTokenStorage::saveToken(QStringLiteral("saved-token")));
  QCOMPARE(YandexTokenStorage::load(), QStringLiteral("saved-token"));
  QCOMPARE(SecretStore::read(QString::fromLatin1(kTokenKey)), QStringLiteral("saved-token"));

  // Открытой копии быть не должно, если секрет сохранился в хранилище.
  QVERIFY(!AppConfig::hasKey(QString::fromLatin1(kTokenKey)));
  QVERIFY(!AppConfig::hasKey(QString::fromLatin1(kLegacyKey)));
}

void TokenStorageTest::saveEmptyRejected() {
  QVERIFY(!YandexTokenStorage::saveToken(QString()));

  QVERIFY(YandexTokenStorage::saveToken(QStringLiteral("saved-token")));
  QVERIFY(!YandexTokenStorage::saveToken(QStringLiteral("   ")));
  QCOMPARE(YandexTokenStorage::load(), QStringLiteral("saved-token"));
}

void TokenStorageTest::migratesCurrentSettings() {
  AppConfig::write(QString::fromLatin1(kTokenKey), QStringLiteral("current-token"));

  QCOMPARE(YandexTokenStorage::load(), QStringLiteral("current-token"));
  QCOMPARE(SecretStore::read(QString::fromLatin1(kTokenKey)), QStringLiteral("current-token"));

  QVERIFY(!AppConfig::hasKey(QString::fromLatin1(kTokenKey)));
  QVERIFY(!AppConfig::hasKey(QString::fromLatin1(kLegacyKey)));
}

void TokenStorageTest::migratesLegacySettings() {
  {
    QSettings legacy = legacySettings();
    legacy.setValue(QString::fromLatin1(kLegacyKey), QStringLiteral("legacy-token"));
    legacy.sync();
  }

  QCOMPARE(YandexTokenStorage::load(), QStringLiteral("legacy-token"));
  QCOMPARE(SecretStore::read(QString::fromLatin1(kTokenKey)), QStringLiteral("legacy-token"));

  // Домен upstream YaMusic не трогаем при обычном запуске: из него только
  // читаем для миграции, а очищаем лишь при явном выходе.
  QSettings legacy = legacySettings();
  QCOMPARE(legacy.value(QString::fromLatin1(kLegacyKey)).toString(),
           QStringLiteral("legacy-token"));
}

void TokenStorageTest::storageTakesPriorityOverSettings() {
  QVERIFY(YandexTokenStorage::saveToken(QStringLiteral("stored-token")));
  AppConfig::write(QString::fromLatin1(kTokenKey), QStringLiteral("old-current"));
  {
    QSettings legacy = legacySettings();
    legacy.setValue(QString::fromLatin1(kLegacyKey), QStringLiteral("old-legacy"));
    legacy.sync();
  }

  QCOMPARE(YandexTokenStorage::load(), QStringLiteral("stored-token"));

  QVERIFY(!AppConfig::hasKey(QString::fromLatin1(kTokenKey)));

  QSettings legacy = legacySettings();
  QCOMPARE(legacy.value(QString::fromLatin1(kLegacyKey)).toString(),
           QStringLiteral("old-legacy"));
}

void TokenStorageTest::clearRemovesAllCopies() {
  QVERIFY(YandexTokenStorage::saveToken(QStringLiteral("saved-token")));
  AppConfig::write(QString::fromLatin1(kTokenKey), QStringLiteral("current-token"));
  AppConfig::write(QString::fromLatin1(kLegacyKey), QStringLiteral("current-legacy"));
  {
    QSettings legacy = legacySettings();
    legacy.setValue(QString::fromLatin1(kTokenKey), QStringLiteral("legacy-token"));
    legacy.setValue(QString::fromLatin1(kLegacyKey), QStringLiteral("legacy-legacy"));
    legacy.sync();
  }

  QVERIFY(YandexTokenStorage::clearToken());
  QVERIFY(SecretStore::read(QString::fromLatin1(kTokenKey)).isEmpty());

  QVERIFY(!AppConfig::hasKey(QString::fromLatin1(kTokenKey)));
  QVERIFY(!AppConfig::hasKey(QString::fromLatin1(kLegacyKey)));
  QVERIFY(!AppConfig::hasKey(QStringLiteral("secrets/") + QString::fromLatin1(kTokenKey)));

  QSettings legacy = legacySettings();
  QVERIFY(!legacy.contains(QString::fromLatin1(kTokenKey)));
  QVERIFY(!legacy.contains(QString::fromLatin1(kLegacyKey)));
}

int main(int argc, char **argv) {
  QTemporaryDir config;
  if (!config.isValid()) return 1;

  qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
  qunsetenv("YANDEX_MUSIC_TOKEN");

  QCoreApplication app(argc, argv);
  QCoreApplication::setOrganizationName(QStringLiteral("KYMusicTokenTests"));
  QCoreApplication::setApplicationName(QStringLiteral("KYMusicTokenTestsCurrent"));
  AppConfig::setTestConfigPath(config.filePath(QStringLiteral("kymusicrc")));
  QSettings::setDefaultFormat(QSettings::IniFormat);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, config.path());

  YandexTokenStorage::setTestMode(true);

  TokenStorageTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_token_storage.moc"
