#include "YandexTokenStorage.h"
#include <QSettings>

#if !defined(Q_OS_ANDROID) && defined(HAVE_KF6_WALLET)
#include <KWallet>
#include <memory>
#endif

namespace {
constexpr const char *OrganizationName = "my.appyamusic";
constexpr const char *ApplicationName = "appYaMusic";
constexpr const char *TokenKey = "yandex/token";

#if !defined(Q_OS_ANDROID) && defined(HAVE_KF6_WALLET)
const QString KWalletFolder = QStringLiteral("KYMusic");
const QString KWalletKey = QStringLiteral("yandex_token");
#endif
} // namespace

QString YandexTokenStorage::load() {
#if !defined(Q_OS_ANDROID) && defined(HAVE_KF6_WALLET)
  if (KWallet::Wallet::isEnabled()) {
    std::unique_ptr<KWallet::Wallet> wallet(
        KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Synchronous));
    if (wallet && wallet->isOpen()) {
      if (wallet->hasFolder(KWalletFolder)) {
        wallet->setFolder(KWalletFolder);
        QString walletToken;
        if (wallet->readPassword(KWalletKey, walletToken) == 0 && !walletToken.isEmpty()) {
          return walletToken;
        }
      }
    }
  }
#endif

  // Fallback и миграция из QSettings
  QSettings appSettings;
  QString token = appSettings.value(TokenKey).toString();
  if (token.isEmpty()) {
    QSettings legacySettings(OrganizationName, ApplicationName);
    token = legacySettings.value(TokenKey).toString();
  }

#if !defined(Q_OS_ANDROID) && defined(HAVE_KF6_WALLET)
  // Если нашли токен в старом конфиге QSettings — выполняем автоматическую миграцию в KWallet
  if (!token.isEmpty() && KWallet::Wallet::isEnabled()) {
    std::unique_ptr<KWallet::Wallet> wallet(
        KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Synchronous));
    if (wallet && wallet->isOpen()) {
      if (!wallet->hasFolder(KWalletFolder)) {
        wallet->createFolder(KWalletFolder);
      }
      if (wallet->setFolder(KWalletFolder)) {
        wallet->writePassword(KWalletKey, token);
      }
    }
  }
#endif

  return token;
}

bool YandexTokenStorage::saveToken(const QString &token) {
  if (token.isEmpty()) {
    return false;
  }

#if !defined(Q_OS_ANDROID) && defined(HAVE_KF6_WALLET)
  if (KWallet::Wallet::isEnabled()) {
    std::unique_ptr<KWallet::Wallet> wallet(
        KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Synchronous));
    if (wallet && wallet->isOpen()) {
      if (!wallet->hasFolder(KWalletFolder)) {
        wallet->createFolder(KWalletFolder);
      }
      if (wallet->setFolder(KWalletFolder)) {
        wallet->writePassword(KWalletKey, token);
      }
    }
  }
#endif

  // Сохраняем в QSettings в качестве надежного локального фолбэка
  QSettings appSettings;
  appSettings.setValue(TokenKey, token);
  appSettings.sync();

  QSettings legacySettings(OrganizationName, ApplicationName);
  legacySettings.setValue(TokenKey, token);
  legacySettings.sync();

  return true;
}

bool YandexTokenStorage::clearToken() {
#if !defined(Q_OS_ANDROID) && defined(HAVE_KF6_WALLET)
  if (KWallet::Wallet::isEnabled()) {
    std::unique_ptr<KWallet::Wallet> wallet(
        KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Synchronous));
    if (wallet && wallet->isOpen()) {
      if (wallet->hasFolder(KWalletFolder)) {
        wallet->setFolder(KWalletFolder);
        wallet->removeEntry(KWalletKey);
      }
    }
  }
#endif

  QSettings appSettings;
  appSettings.remove(TokenKey);
  appSettings.remove("yandex/token");
  appSettings.remove("token");
  appSettings.sync();

  QSettings legacySettings(OrganizationName, ApplicationName);
  legacySettings.remove(TokenKey);
  legacySettings.remove("yandex/token");
  legacySettings.remove("token");
  legacySettings.sync();

  return true;
}
