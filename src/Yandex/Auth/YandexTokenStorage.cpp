#include "YandexTokenStorage.h"

#include "../../Security/SecretStore.h"

#include <QDebug>
#include <QSettings>

namespace {
constexpr const char *OrganizationName = "my.appyamusic";
constexpr const char *ApplicationName = "appYaMusic";
constexpr const char *TokenKey = "yandex/token";
constexpr const char *LegacyKey = "token";
constexpr const char *TestLegacyApplicationName = "KYMusicTokenTestsLegacy";

bool g_testMode = false;

QString secretAccount() {
  return QString::fromLatin1(TokenKey);
}

// Текущие настройки приложения: на рабочей машине это домен из main()
// (KDE/kymusic), в тестах — домен, заданный тестовым приложением.
QSettings currentSettings() {
  return QSettings();
}

// Прежнее хранилище KYMusic — явный домен my.appyamusic/appYaMusic.
// В тестовом режиме подменяется отдельным доменом, чтобы не задеть
// настоящие настройки.
QSettings legacySettings() {
  if (g_testMode) {
    return QSettings(QString::fromLatin1(OrganizationName),
                     QString::fromLatin1(TestLegacyApplicationName));
  }
  return QSettings(QString::fromLatin1(OrganizationName),
                   QString::fromLatin1(ApplicationName));
}

QString readSettingsToken(QSettings &settings) {
  QString token = settings.value(QString::fromLatin1(TokenKey)).toString().trimmed();
  if (token.isEmpty()) {
    token = settings.value(QString::fromLatin1(LegacyKey)).toString().trimmed();
  }
  return token;
}

bool clearSettingsToken(QSettings &settings) {
  settings.remove(QString::fromLatin1(TokenKey));
  settings.remove(QString::fromLatin1(LegacyKey));
  settings.sync();
  return settings.status() == QSettings::NoError;
}

// Убирает открытые копии только из собственных настроек KYMusic.
// Домен my.appyamusic/appYaMusic принадлежит upstream YaMusic: его
// читаем лишь как источник миграции и не удаляем при обычном запуске.
bool clearCurrentCopies() {
  QSettings current = currentSettings();
  return clearSettingsToken(current);
}

// Сохраняет токен в защищённое хранилище (или в запасной secrets/…
// в настройках, если системного хранилища нет) и только после успешной
// записи и проверки чтением убирает старые открытые копии KYMusic.
bool persistToken(const QString &token) {
  const QString trimmed = token.trimmed();
  if (trimmed.isEmpty()) return false;

  if (!SecretStore::write(secretAccount(), trimmed)) return false;
  if (SecretStore::read(secretAccount()).trimmed() != trimmed) return false;

  clearCurrentCopies();
  return true;
}
} // namespace

void YandexTokenStorage::setTestMode(bool enabled) {
  g_testMode = enabled;
  SecretStore::setTestMode(enabled);
}

QString YandexTokenStorage::load() {
  const QString account = secretAccount();
  QString token = SecretStore::read(account).trimmed();
  if (!token.isEmpty()) {
    // Токен мог остаться в старых открытых копиях KYMusic — убираем их
    // независимо от того, нашли мы его в системном хранилище или нет.
    clearCurrentCopies();
    return token;
  }

  // Миграция из текущих настроек приложения: раньше токен лежал там
  // открытым текстом. Удаляем старую копию только после успешной записи.
  QSettings current = currentSettings();
  token = readSettingsToken(current);
  if (!token.isEmpty()) {
    if (!persistToken(token)) {
      qWarning() << "YandexTokenStorage: не удалось перенести токен из настроек";
    }
    return token;
  }

  // Миграция из прежнего явного домена my.appyamusic/appYaMusic.
  QSettings legacy = legacySettings();
  token = readSettingsToken(legacy);
  if (token.isEmpty()) return {};

  if (!persistToken(token)) {
    qWarning() << "YandexTokenStorage: не удалось перенести токен из старого домена";
  }
  return token;
}

bool YandexTokenStorage::saveToken(const QString &token) {
  return persistToken(token);
}

bool YandexTokenStorage::clearToken() {
  // Ошибка системного хранилища (например, закрытый кошелёк) не должна
  // мешать выходу, но и считаться успешным выходом тоже не может:
  // иначе после перезапуска токен вернётся из хранилища.
  bool ok = SecretStore::remove(secretAccount());
  if (!ok) {
    qWarning() << "YandexTokenStorage: возможно, не удалось удалить токен из системного хранилища";
  }

  QSettings current = currentSettings();
  QSettings legacy = legacySettings();

  // Подчищаем копии прежних версий, иначе миграция вернула бы токен.
  ok = clearSettingsToken(current) && ok;
  ok = clearSettingsToken(legacy) && ok;

  return ok;
}
