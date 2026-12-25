#pragma once

#include <KConfigGroup>
#include <KSharedConfig>
#include <QByteArray>
#include <QList>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

// Единая точка доступа к настройкам приложения.
//
// Хранилище — KConfig/KSharedConfig в файле ~/.config/kymusicrc (или
// $XDG_CONFIG_HOME/kymusicrc). Все обращения к настройкам из C++ должны
// идти через этот класс, чтобы файл был один и формат не смешивался.
class AppConfig {
public:
  struct MigrationResult {
    int total = 0;
    int migrated = 0;
    int existing = 0;
    int failed = 0;
  };

  static KSharedConfig::Ptr config();
  static KConfigGroup group(const QString &path);
  static KConfigGroup groupForKey(const QString &key, QString *entryName = nullptr);

  template <typename T>
  static T read(const QString &key, const T &defaultValue) {
    QString entry;
    KConfigGroup group = groupForKey(key, &entry);
    return group.readEntry(entry, defaultValue);
  }

  static QVariantMap readJsonMap(const QString &key);

  static bool hasKey(const QString &key);
  static void write(const QString &key, bool value, bool sync = true);
  static void write(const QString &key, int value, bool sync = true);
  static void write(const QString &key, qint64 value, bool sync = true);
  static void write(const QString &key, double value, bool sync = true);
  static void write(const QString &key, const QString &value, bool sync = true);
  static void write(const QString &key, const char *value, bool sync = true) {
    write(key, QString::fromUtf8(value), sync);
  }
  static void write(const QString &key, const QStringList &value, bool sync = true);
  static void write(const QString &key, const QByteArray &value, bool sync = true);
  static void write(const QString &key, const QVariantMap &value, bool sync = true);
  static void write(const QString &key, const QVariantList &value, bool sync = true);
  static bool remove(const QString &key, bool sync = true);
  static bool sync();

  static QString filePath();
  static QString legacyFilePath();

  // Тесты: подменить путь к kymusicrc, чтобы не трогать настоящие настройки.
  static void setTestConfigPath(const QString &path);
  static void clearTestConfigPath();

  // Переносит ключи из старого QSettings-хранилища в KConfig, не перетирая
  // уже существующие ключи. Возвращает статистику переноса.
  static MigrationResult migrateLegacy(QSettings &legacy, KConfig &target);
  static void migrateLegacyIfNeeded();

private:
  static bool writeVariant(KConfigGroup &group, const QString &entry, const QVariant &value);
};
