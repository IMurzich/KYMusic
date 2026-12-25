#include "../src/Security/SecretStore.h"
#include "../src/Core/AppConfig.h"

#include <QTemporaryDir>
#include <QtTest>

// Запасной путь SecretStore (KConfig): именно он работает на неподписанных
// сборках macOS, на Android и на Linux без доступного хранилища, поэтому
// проверяется отдельно.
class SecretStoreTest : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void roundTrip();
  void removeClears();
  void missingIsEmpty();
#if defined(Q_OS_WIN)
  void dpapiRoundTrip();
#endif

private:
  QTemporaryDir m_dir;
};

void SecretStoreTest::initTestCase() {
  QCoreApplication::setOrganizationName(QStringLiteral("KYMusicSecretTest"));
  QCoreApplication::setApplicationName(QStringLiteral("SecretStoreTest"));
  QVERIFY(m_dir.isValid());
  AppConfig::setTestConfigPath(m_dir.filePath(QStringLiteral("kymusicrc")));
  SecretStore::setTestMode(true);
}

void SecretStoreTest::roundTrip() {
  QVERIFY(SecretStore::write(QStringLiteral("yandex/token"),
                             QStringLiteral("secret-token")));
  QCOMPARE(SecretStore::read(QStringLiteral("yandex/token")),
           QStringLiteral("secret-token"));
}

void SecretStoreTest::removeClears() {
  QVERIFY(SecretStore::write(QStringLiteral("yandex/token"),
                             QStringLiteral("secret-token")));
  QVERIFY(SecretStore::remove(QStringLiteral("yandex/token")));
  QVERIFY(SecretStore::read(QStringLiteral("yandex/token")).isEmpty());
}

void SecretStoreTest::missingIsEmpty() {
  QVERIFY(SecretStore::read(QStringLiteral("no/such/key")).isEmpty());
}

#if defined(Q_OS_WIN)
// Проверка настоящего DPAPI с временным INI-каталогом: в реестр тест не
// пишет, но первый вызов DPAPI может создать мастер-ключ в профиле раннера
// (в CI это безвредно).
void SecretStoreTest::dpapiRoundTrip() {
  SecretStore::setTestMode(false);

  const QString account = QStringLiteral("dpapi/test");
  const QString plainKey = QStringLiteral("secrets/") + account;
  const QString cipherKey = QStringLiteral("secrets-dpapi/") + account;

  QVERIFY(SecretStore::write(account, QStringLiteral("dpapi-secret")));
  QCOMPARE(SecretStore::read(account), QStringLiteral("dpapi-secret"));

  QVERIFY(!AppConfig::hasKey(plainKey));
  QVERIFY(AppConfig::hasKey(cipherKey));

  // Открытая копия переносится в DPAPI, а не считается токеном сама по себе.
  AppConfig::write(plainKey, QStringLiteral("plain-fallback"));
  QCOMPARE(SecretStore::read(account), QStringLiteral("dpapi-secret"));
  QVERIFY(!AppConfig::hasKey(plainKey));

  QVERIFY(SecretStore::remove(account));
  QVERIFY(SecretStore::read(account).isEmpty());
  QVERIFY(!AppConfig::hasKey(cipherKey));
  QVERIFY(!AppConfig::hasKey(plainKey));

  SecretStore::setTestMode(true);
}
#endif

QTEST_GUILESS_MAIN(SecretStoreTest)

#include "tst_secret_store.moc"
