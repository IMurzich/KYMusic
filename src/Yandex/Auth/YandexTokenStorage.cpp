#include "YandexTokenStorage.h"

#include "../../Security/SecretStore.h"
#include "../../Core/AppConfig.h"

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

// Прежнее хранилище KYMusic — явный домен my.appyamusic/appYaMusic.
// В тестовом режиме подменяется отдельным доменом, чтобы не задеть
// настоящие настройки. Хранилище читается только для миграции.
QSettings legacySettings() {
  if (g_testMode) {
    return QSettings(QString::fromLatin1(OrganizationName),
                     QString::fromLatin1(TestLegacyApplicationName));
  }
  return QSettings(QString::fromLatin1(OrganizationName),
                   QString::fromLatin1(ApplicationName));
}

QString readCurrentSettingsToken() {
  QString token = AppConfig::read<QString>(QString::fromLatin1(TokenKey), QString()).trimmed();
  if (token.isEmpty()) {
    token = AppConfig::read<QString>(QString::fromLatin1(LegacyKey), QString()).trimmed();
  }
  return token;
}

bool clearCurrentSettingsToken() {
  bool ok = AppConfig::remove(QString::fromLatin1(TokenKey));
  ok = AppConfig::remove(QString::fromLatin1(LegacyKey)) && ok;
  return ok;
}

QString readLegacySettingsToken(QSettings &settings) {
  QString token = settings.value(QString::fromLatin1(TokenKey)).toString().trimmed();
  if (token.isEmpty()) {
    token = settings.value(QString::fromLatin1(LegacyKey)).toString().trimmed();
  }
  return token;
}

bool clearLegacySettingsToken(QSettings &settings) {
  settings.remove(QString::fromLatin1(TokenKey));
  settings.remove(QString::fromLatin1(LegacyKey));
  settings.sync();
  return settings.status() == QSettings::NoError;
}

// Убирает открытые копии только из собственных настроек KYMusic.
// Домен my.appyamusic/appYaMusic принадлежит upstream YaMusic: его
// читаем лишь как источник миграции и не удаляем при обычном запуске.
bool clearCurrentCopies() {
  return clearCurrentSettingsToken();
}

// Сохраняет токен в защищённое хранилище (или в запасной secrets/…
// в kymusicrc, если системного хранилища нет) и только после успешной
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
  token = readCurrentSettingsToken();
  if (!token.isEmpty()) {
    if (!persistToken(token)) {
      qWarning() << "YandexTokenStorage: не удалось перенести токен из настроек";
    }
    return token;
  }

  // Миграция из прежнего явного домена my.appyamusic/appYaMusic.
  QSettings legacy = legacySettings();
  token = readLegacySettingsToken(legacy);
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

  // Подчищаем копии прежних версий, иначе миграция вернула бы токен.
  ok = clearCurrentSettingsToken() && ok;

  QSettings legacy = legacySettings();
  ok = clearLegacySettingsToken(legacy) && ok;

  return ok;
}
