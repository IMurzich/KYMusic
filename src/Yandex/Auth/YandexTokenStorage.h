#pragma once

#include <QString>

class YandexTokenStorage {
public:
  static QString load();
  static bool saveToken(const QString &token);
  static bool clearToken();

  // Тесты: отдельные имена настроек и ничего в системных хранилищах,
  // иначе прогон тестов читает и стирает настоящий токен.
  static void setTestMode(bool enabled);
};
