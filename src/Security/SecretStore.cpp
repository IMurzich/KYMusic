// glib/libsecret объявляют поле signals, а Qt определяет signals как макрос.
// Поэтому glib-заголовки включаем раньше Qt.
#if defined(YAMUSIC_HAVE_LIBSECRET)
#include <libsecret/secret.h>
#endif

#include "SecretStore.h"

#include "../Core/AppConfig.h"

#include <QDebug>

#include <atomic>

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && defined(HAVE_KF6_WALLET)
#include <KWallet>
#include <memory>
#endif

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && \
    (defined(HAVE_KF6_WALLET) || defined(YAMUSIC_HAVE_LIBSECRET))
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#endif

#if defined(Q_OS_MACOS)
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#endif

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
// windows.h даёт базовые типы, wincrypt.h — DATA_BLOB для DPAPI.
#include <windows.h>
#include <wincrypt.h>
#include <dpapi.h>
#endif

namespace {

// Имена не должны совпадать с upstream YaMusic: при совместной установке
// иначе одна программа могла бы читать и удалять секреты другой.
constexpr auto kService = "KYMusic";
constexpr auto kWalletFolder = "KYMusic";
bool g_testMode = false;

QString settingsKey(const QString &account) {
  return QStringLiteral("secrets/") + account;
}

QString settingsRead(const QString &account) {
  QString entry;
  KConfigGroup group = AppConfig::groupForKey(settingsKey(account), &entry);
  if (!group.hasKey(entry)) return {};
  return group.readEntry(entry, QString());
}

bool settingsWrite(const QString &account, const QString &secret) {
  QString entry;
  KConfigGroup group = AppConfig::groupForKey(settingsKey(account), &entry);
  group.writeEntry(entry, secret);
  return group.sync();
}

bool settingsRemove(const QString &account) {
  QString entry;
  KConfigGroup group = AppConfig::groupForKey(settingsKey(account), &entry);
  if (group.hasKey(entry)) {
    group.deleteEntry(entry);
  }
  return group.sync();
}

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && \
    (defined(HAVE_KF6_WALLET) || defined(YAMUSIC_HAVE_LIBSECRET))
// Проверяем, что служба уже зарегистрирована в сессии, а не пытаемся её
// запустить: иначе синхронное открытие кошелька может заблокировать старт
// приложения до ответа пользователя на запрос пароля.
bool sessionServiceRegistered(const char *name) {
  QDBusConnectionInterface *iface = QDBusConnection::sessionBus().interface();
  if (iface == nullptr) return false;

  const QDBusReply<bool> reply = iface->isServiceRegistered(QString::fromLatin1(name));
  return reply.isValid() && reply.value();
}
#endif

#if defined(Q_OS_WIN)
// DPAPI шифрует данные ключом текущего пользователя: расшифровать их
// может только он же на этой машине. В KConfig шифротекст (QByteArray)
// сохраняется в виде экранированных байтов.
QByteArray dpapiProtect(const QByteArray &plain) {
  DATA_BLOB input{static_cast<DWORD>(plain.size()),
                  reinterpret_cast<BYTE *>(const_cast<char *>(plain.constData()))};
  DATA_BLOB output{};

  if (!CryptProtectData(&input, L"KYMusic", nullptr, nullptr, nullptr,
                        CRYPTPROTECT_UI_FORBIDDEN, &output)) {
    return {};
  }

  const QByteArray cipher(reinterpret_cast<const char *>(output.pbData), int(output.cbData));
  LocalFree(output.pbData);
  return cipher;
}

QByteArray dpapiUnprotect(const QByteArray &cipher) {
  if (cipher.isEmpty()) return {};

  DATA_BLOB input{static_cast<DWORD>(cipher.size()),
                  reinterpret_cast<BYTE *>(const_cast<char *>(cipher.constData()))};
  DATA_BLOB output{};

  if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &output)) {
    return {};
  }

  const QByteArray plain(reinterpret_cast<const char *>(output.pbData), int(output.cbData));
  LocalFree(output.pbData);
  return plain;
}

// Шифротекст DPAPI хранится под отдельным ключом: открытый запасной
// вариант secrets/<account> должен оставаться строковым и удаляться
// после успешной записи, не затрагивая сам шифротекст.
QString dpapiStorageKey(const QString &account) {
  return QStringLiteral("secrets-dpapi/") + account;
}

QString dpapiRead(const QString &account) {
  QString entry;
  KConfigGroup group = AppConfig::groupForKey(dpapiStorageKey(account), &entry);
  if (!group.hasKey(entry)) return {};

  const QByteArray cipher = group.readEntry(entry, QByteArray());
  return QString::fromUtf8(dpapiUnprotect(cipher));
}

bool dpapiWrite(const QString &account, const QString &secret) {
  const QByteArray cipher = dpapiProtect(secret.toUtf8());

  if (cipher.isEmpty()) return false;

  QString entry;
  KConfigGroup group = AppConfig::groupForKey(dpapiStorageKey(account), &entry);
  group.writeEntry(entry, cipher);
  return group.sync();
}

bool dpapiRemove(const QString &account) {
  QString entry;
  KConfigGroup group = AppConfig::groupForKey(dpapiStorageKey(account), &entry);
  if (group.hasKey(entry)) {
    group.deleteEntry(entry);
  }
  return group.sync();
}
#endif

#if defined(Q_OS_MACOS)
// Keychain привязан к подписи приложения: у ad-hoc сборки она меняется
// при каждой пересборке, и чтение потребовало бы подтверждения.
bool hasStableSignature() {
  SecCodeRef self = nullptr;
  if (SecCodeCopySelf(kSecCSDefaultFlags, &self) != errSecSuccess) return false;

  bool stable = false;
  CFDictionaryRef information = nullptr;

  if (SecCodeCopySigningInformation(self, kSecCSSigningInformation, &information) ==
      errSecSuccess) {
    const auto flags = static_cast<CFNumberRef>(
        CFDictionaryGetValue(information, kSecCodeInfoFlags));
    uint32_t value = 0;

    if (flags != nullptr && CFNumberGetValue(flags, kCFNumberSInt32Type, &value)) {
      stable = (value & kSecCodeSignatureAdhoc) == 0;
    }

    CFRelease(information);
  }

  CFRelease(self);
  return stable;
}

CFDictionaryRef keychainQuery(const CFStringRef service, const CFStringRef accountRef) {
  const void *keys[] = {kSecClass, kSecAttrService, kSecAttrAccount};
  const void *values[] = {kSecClassGenericPassword, service, accountRef};

  return CFDictionaryCreate(nullptr, keys, values, 3, &kCFTypeDictionaryKeyCallBacks,
                            &kCFTypeDictionaryValueCallBacks);
}

QString keychainRead(const QString &account) {
  const CFStringRef service = QString::fromLatin1(kService).toCFString();
  const CFStringRef accountRef = account.toCFString();

  const void *keys[] = {kSecClass, kSecAttrService, kSecAttrAccount, kSecReturnData,
                        kSecMatchLimit};
  const void *values[] = {kSecClassGenericPassword, service, accountRef, kCFBooleanTrue,
                          kSecMatchLimitOne};
  CFDictionaryRef query = CFDictionaryCreate(nullptr, keys, values, 5,
                                             &kCFTypeDictionaryKeyCallBacks,
                                             &kCFTypeDictionaryValueCallBacks);

  CFTypeRef result = nullptr;
  const OSStatus status = SecItemCopyMatching(query, &result);

  CFRelease(query);
  CFRelease(service);
  CFRelease(accountRef);

  if (status != errSecSuccess || result == nullptr) {
    if (result != nullptr) CFRelease(result);
    return {};
  }

  QString secret;

  if (CFGetTypeID(result) == CFDataGetTypeID()) {
    const auto data = static_cast<CFDataRef>(result);
    secret = QString::fromUtf8(reinterpret_cast<const char *>(CFDataGetBytePtr(data)),
                               int(CFDataGetLength(data)));
  }

  CFRelease(result);
  return secret;
}

bool keychainWrite(const QString &account, const QString &secret) {
  const QByteArray bytes = secret.toUtf8();
  const CFDataRef data = CFDataCreate(
      nullptr, reinterpret_cast<const UInt8 *>(bytes.constData()), bytes.size());
  const CFStringRef service = QString::fromLatin1(kService).toCFString();
  const CFStringRef accountRef = account.toCFString();

  CFDictionaryRef query = keychainQuery(service, accountRef);

  const void *addKeys[] = {kSecClass, kSecAttrService, kSecAttrAccount, kSecValueData};
  const void *addValues[] = {kSecClassGenericPassword, service, accountRef, data};
  CFDictionaryRef attributes = CFDictionaryCreate(nullptr, addKeys, addValues, 4,
                                                  &kCFTypeDictionaryKeyCallBacks,
                                                  &kCFTypeDictionaryValueCallBacks);

  OSStatus status = SecItemAdd(attributes, nullptr);

  if (status == errSecDuplicateItem) {
    const void *updateKeys[] = {kSecValueData};
    const void *updateValues[] = {data};
    CFDictionaryRef update = CFDictionaryCreate(nullptr, updateKeys, updateValues, 1,
                                                &kCFTypeDictionaryKeyCallBacks,
                                                &kCFTypeDictionaryValueCallBacks);

    status = SecItemUpdate(query, update);
    CFRelease(update);
  }

  CFRelease(attributes);
  CFRelease(query);
  CFRelease(data);
  CFRelease(service);
  CFRelease(accountRef);

  return status == errSecSuccess;
}

bool keychainRemove(const QString &account) {
  const CFStringRef service = QString::fromLatin1(kService).toCFString();
  const CFStringRef accountRef = account.toCFString();
  CFDictionaryRef query = keychainQuery(service, accountRef);

  const OSStatus status = SecItemDelete(query);

  CFRelease(query);
  CFRelease(service);
  CFRelease(accountRef);

  return status == errSecSuccess || status == errSecItemNotFound;
}
#else
// На остальных платформах Keychain нет: эти функции не вызываются
// (systemStoreRead/Write/Remove туда не доходят), но должны существовать.
QString keychainRead(const QString &) {
  return {};
}

bool keychainWrite(const QString &, const QString &) {
  return false;
}

bool keychainRemove(const QString &) {
  return true;
}
#endif

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && defined(HAVE_KF6_WALLET)
// Имя записи в кошельке: путь учётной записи превращается в имя без слэшей.
// Для токена yandex/token получается прежний ключ yandex_token.
QString walletKey(const QString &account) {
  QString key = account;
  key.replace(QLatin1Char('/'), QLatin1Char('_'));
  return key;
}

// Служба кошелька зарегистрирована в сессии. Само решение кэшируется на
// процесс: если пользователь отменил запрос пароля, повторно дёргать
// кошелёк при каждом чтении или записи не нужно.
bool walletConfigured() {
  static const bool configured =
      sessionServiceRegistered("org.kde.kwalletd6") && KWallet::Wallet::isEnabled();
  return configured;
}

std::atomic<bool> g_walletOpenFailed{false};

bool walletAvailable() {
  return walletConfigured() && !g_walletOpenFailed.load(std::memory_order_acquire);
}

std::unique_ptr<KWallet::Wallet> openWallet() {
  if (g_walletOpenFailed.load(std::memory_order_acquire)) return {};

  std::unique_ptr<KWallet::Wallet> wallet(
      KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0,
                                  KWallet::Wallet::Synchronous));

  if (!wallet || !wallet->isOpen()) {
    g_walletOpenFailed.store(true, std::memory_order_release);
    return {};
  }

  return wallet;
}

QString walletRead(const QString &account) {
  if (!walletAvailable()) return {};

  std::unique_ptr<KWallet::Wallet> wallet = openWallet();
  if (!wallet) return {};

  if (!wallet->hasFolder(QLatin1String(kWalletFolder)) ||
      !wallet->setFolder(QLatin1String(kWalletFolder))) {
    return {};
  }

  QString secret;

  if (wallet->readPassword(walletKey(account), secret) == 0 && !secret.isEmpty()) {
    return secret;
  }

  return {};
}

bool walletWrite(const QString &account, const QString &secret) {
  if (!walletAvailable()) return false;

  std::unique_ptr<KWallet::Wallet> wallet = openWallet();
  if (!wallet) return false;

  if (!wallet->hasFolder(QLatin1String(kWalletFolder)) &&
      !wallet->createFolder(QLatin1String(kWalletFolder))) {
    return false;
  }

  if (!wallet->setFolder(QLatin1String(kWalletFolder))) return false;

  const QString key = walletKey(account);
  if (wallet->writePassword(key, secret) != 0) return false;

  // Проверяем запись чтением: KWallet мог не сохранить значение, а
  // сообщать об успехе.
  QString stored;
  return wallet->readPassword(key, stored) == 0 && stored == secret;
}

bool walletRemove(const QString &account) {
  if (!walletConfigured()) return true;

  // Если кошелёк ранее не открылся, нельзя утверждать, что секрет удалён:
  // возвращаем ошибку, чтобы выход не считался успешным.
  if (!walletAvailable()) return false;

  std::unique_ptr<KWallet::Wallet> wallet = openWallet();
  if (!wallet) return false;

  if (!wallet->hasFolder(QLatin1String(kWalletFolder)) ||
      !wallet->setFolder(QLatin1String(kWalletFolder))) {
    return true;
  }

  const QString key = walletKey(account);

  if (wallet->hasEntry(key)) wallet->removeEntry(key);

  return !wallet->hasEntry(key);
}
#endif

#if defined(YAMUSIC_HAVE_LIBSECRET)
// libsecret работает через Secret Service (GNOME Keyring и совместимые).
// Если служба не запущена, вызовы возвращают ошибку — тогда SecretStore
// откатывается на настройки, как на платформах без хранилища.
const SecretSchema *libsecretSchema() {
  static const SecretSchema schema = {
      "org.kymusic.Secret",
      SECRET_SCHEMA_NONE,
      {
          {"account", SECRET_SCHEMA_ATTRIBUTE_STRING},
          {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING},
      },
  };

  return &schema;
}

bool libsecretServiceRegistered() {
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
  static const bool registered = sessionServiceRegistered("org.freedesktop.secrets");
  return registered;
#else
  return false;
#endif
}

// Если Secret Service отказал (запертая связка ключей, отменённый запрос),
// запоминаем это до конца процесса, чтобы не спрашивать пользователя
// несколько раз подряд.
std::atomic<bool> g_libsecretFailed{false};

bool libsecretAvailable() {
  return libsecretServiceRegistered() &&
         !g_libsecretFailed.load(std::memory_order_acquire);
}

QString libsecretRead(const QString &account) {
  if (!libsecretAvailable()) return {};

  GError *error = nullptr;
  gchar *value = secret_password_lookup_sync(libsecretSchema(), nullptr, &error, "account",
                                             account.toUtf8().constData(), nullptr);

  if (error != nullptr) {
    g_error_free(error);
    g_libsecretFailed.store(true, std::memory_order_release);
    return {};
  }
  if (value == nullptr) return {};

  const QString secret = QString::fromUtf8(value);
  secret_password_free(value);
  return secret;
}

bool libsecretWrite(const QString &account, const QString &secret) {
  if (!libsecretAvailable()) return false;

  GError *error = nullptr;
  const gboolean stored = secret_password_store_sync(
      libsecretSchema(), SECRET_COLLECTION_DEFAULT, "KYMusic", secret.toUtf8().constData(),
      nullptr, &error, "account", account.toUtf8().constData(), nullptr);

  if (error != nullptr) {
    g_error_free(error);
    g_libsecretFailed.store(true, std::memory_order_release);
  }

  return stored && error == nullptr;
}

bool libsecretRemove(const QString &account) {
  if (!libsecretServiceRegistered()) return true;

  // Если связка ранее не сработала, нельзя подтвердить удаление.
  if (!libsecretAvailable()) return false;

  GError *error = nullptr;
  const gboolean removed = secret_password_clear_sync(
      libsecretSchema(), nullptr, &error, "account", account.toUtf8().constData(), nullptr);

  if (error != nullptr) {
    g_error_free(error);
    g_libsecretFailed.store(true, std::memory_order_release);
    return false;
  }

  // removed ложен и при отсутствии записи, поэтому ориентируемся на ошибку.
  Q_UNUSED(removed);
  return true;
}
#endif

// Системное хранилище секретов: Keychain на macOS, DPAPI на Windows,
// KWallet или libsecret на Linux.
bool useSystemStore() {
  if (g_testMode) return false;
#if defined(Q_OS_MACOS)
  return SecretStore::keychainAvailable();
#elif defined(Q_OS_WIN)
  return true;
#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
  bool available = false;
#if defined(HAVE_KF6_WALLET)
  available = available || walletConfigured();
#endif
#if defined(YAMUSIC_HAVE_LIBSECRET)
  available = available || libsecretAvailable();
#endif
  return available;
#else
  return false;
#endif
}

QString systemStoreRead(const QString &account) {
#if defined(Q_OS_MACOS)
  return keychainRead(account);
#elif defined(Q_OS_WIN)
  return dpapiRead(account);
#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
  QString secret;
#if defined(HAVE_KF6_WALLET)
  secret = walletRead(account);
#endif
#if defined(YAMUSIC_HAVE_LIBSECRET)
  if (secret.isEmpty()) secret = libsecretRead(account);
#endif
  return secret;
#else
  Q_UNUSED(account);
  return {};
#endif
}

bool systemStoreWrite(const QString &account, const QString &secret) {
#if defined(Q_OS_MACOS)
  return keychainWrite(account, secret);
#elif defined(Q_OS_WIN)
  return dpapiWrite(account, secret);
#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
  // Если KWallet не открылся (отменён запрос пароля, ошибка записи),
  // пробуем Secret Service, а не сразу открытый запасной ключ.
#if defined(HAVE_KF6_WALLET)
  if (walletAvailable() && walletWrite(account, secret)) return true;
#endif
#if defined(YAMUSIC_HAVE_LIBSECRET)
  if (libsecretAvailable()) return libsecretWrite(account, secret);
#endif
  Q_UNUSED(account);
  Q_UNUSED(secret);
  return false;
#else
  Q_UNUSED(account);
  Q_UNUSED(secret);
  return false;
#endif
}

bool systemStoreRemove(const QString &account) {
  bool ok = true;

#if defined(Q_OS_MACOS)
  if (SecretStore::keychainAvailable()) ok = keychainRemove(account) && ok;
#elif defined(Q_OS_WIN)
  ok = dpapiRemove(account) && ok;
#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
#if defined(HAVE_KF6_WALLET)
  if (walletConfigured()) ok = walletRemove(account) && ok;
#endif
#if defined(YAMUSIC_HAVE_LIBSECRET)
  if (libsecretAvailable()) ok = libsecretRemove(account) && ok;
#endif
#else
  Q_UNUSED(account);
#endif

  return ok;
}

} // namespace

bool SecretStore::keychainAvailable() {
#if defined(Q_OS_MACOS)
  static const bool available = hasStableSignature();
  return available;
#else
  return false;
#endif
}

void SecretStore::setTestMode(bool enabled) {
  g_testMode = enabled;
}

QString SecretStore::read(const QString &account) {
  if (useSystemStore()) {
    QString secret = systemStoreRead(account);
    if (!secret.isEmpty()) {
      // Открытая копия могла остаться от периода, когда системное хранилище
      // было недоступно: убираем её, раз настоящий секрет найден.
      settingsRemove(account);
      return secret;
    }

    // Перенос из открытых настроек: после успешной записи в системное
    // хранилище открытая копия удаляется.
    secret = settingsRead(account);
    if (!secret.isEmpty()) {
      if (systemStoreWrite(account, secret)) {
        settingsRemove(account);
      } else {
        qWarning() << "SecretStore: не удалось перенести секрет в системное хранилище";
      }
      return secret;
    }
    return {};
  }

  return settingsRead(account);
}

bool SecretStore::write(const QString &account, const QString &secret) {
  if (useSystemStore()) {
    if (systemStoreWrite(account, secret)) {
      settingsRemove(account);
      return true;
    }

    qWarning() << "SecretStore: системное хранилище недоступно, секрет сохранён в настройках";
  }

  return settingsWrite(account, secret);
}

bool SecretStore::remove(const QString &account) {
  bool ok = true;

  // Чистим все хранилища, а не только активное: старые версии могли успеть
  // записать секрет в другое место, и иначе он вернулся бы при чтении.
  if (!g_testMode) ok = systemStoreRemove(account) && ok;

  return settingsRemove(account) && ok;
}
