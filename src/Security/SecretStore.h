#pragma once

#include <QString>

// Секреты приложения (токен Яндекса).
//
// macOS: Keychain для сборок со стабильной подписью. Windows: DPAPI под
// текущим пользователем. Linux: KWallet (если его служба уже запущена),
// затем libsecret (Secret Service), иначе настройки KConfig (kymusicrc).
// Ad-hoc и неподписанные сборки macOS, Android и системы без доступного
// хранилища используют kymusicrc. Тесты принудительно работают через него.
namespace SecretStore {

bool keychainAvailable();

QString read(const QString &account);
bool write(const QString &account, const QString &secret);
bool remove(const QString &account);

// Тесты: не трогать настоящие хранилища и системные настройки.
void setTestMode(bool enabled);

} // namespace SecretStore
