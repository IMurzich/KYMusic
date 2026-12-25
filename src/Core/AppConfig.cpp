#include "AppConfig.h"

#include <KConfig>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMetaType>
#include <QStandardPaths>

namespace {

QString g_testConfigPath;
QString g_loadedPath;
KSharedConfig::Ptr g_config;

bool splitKey(const QString &key, QString *groupName, QString *entryName) {
  const QString trimmed = key.trimmed();
  if (trimmed.isEmpty()) return false;

  const int slash = trimmed.lastIndexOf(QLatin1Char('/'));
  if (slash < 0) {
    // Ключи без группы QSettings кладёт в General; KConfigGroup с пустым
    // именем — это <default>, поэтому явно используем General.
    *groupName = QStringLiteral("General");
    *entryName = trimmed;
    return true;
  }

  const QString group = trimmed.left(slash);
  const QString entry = trimmed.mid(slash + 1);
  if (group.isEmpty() || entry.isEmpty()) return false;

  *groupName = group;
  *entryName = entry;
  return true;
}


bool isSecretKey(const QString &key) {
  const QString k = key.trimmed();
  return k == QStringLiteral("yandex/token") || k == QStringLiteral("token") ||
      k.startsWith(QStringLiteral("secrets/")) ||
      k.startsWith(QStringLiteral("secrets-dpapi/"));
}

void removeSecretKeys(QSettings &settings) {
  const QStringList keys = settings.allKeys();
  bool changed = false;
  for (const QString &key : keys) {
    if (!isSecretKey(key)) continue;
    settings.remove(key);
    changed = true;
  }
  if (changed) settings.sync();
}

} // namespace

KSharedConfig::Ptr AppConfig::config() {
  const QString path =
      g_testConfigPath.isEmpty() ? QStringLiteral("kymusicrc") : g_testConfigPath;

  if (!g_config || g_loadedPath != path) {
    g_config = KSharedConfig::openConfig(path, KConfig::SimpleConfig);
    g_loadedPath = path;
  }

  return g_config;
}

KConfigGroup AppConfig::group(const QString &path) {
  const QString normalized = path.trimmed().isEmpty() ? QStringLiteral("General") : path;
  return KConfigGroup(config().data(), normalized);
}

KConfigGroup AppConfig::groupForKey(const QString &key, QString *entryName) {
  QString groupName;
  QString entry;
  if (!splitKey(key, &groupName, &entry)) {
    if (entryName) *entryName = key.trimmed();
    return KConfigGroup(config().data(), QStringLiteral("General"));
  }
  if (entryName) *entryName = entry;
  return KConfigGroup(config().data(), groupName);
}

QVariantMap AppConfig::readJsonMap(const QString &key) {
  const QString json = read<QString>(key, QString());
  if (json.isEmpty()) return {};

  QJsonParseError parseError;
  const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) return {};

  return document.object().toVariantMap();
}

bool AppConfig::hasKey(const QString &key) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  return group.hasKey(entry);
}

void AppConfig::write(const QString &key, bool value, bool syncAfter) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  group.writeEntry(entry, value);
  if (syncAfter) group.sync();
}

void AppConfig::write(const QString &key, int value, bool syncAfter) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  group.writeEntry(entry, value);
  if (syncAfter) group.sync();
}

void AppConfig::write(const QString &key, qint64 value, bool syncAfter) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  group.writeEntry(entry, value);
  if (syncAfter) group.sync();
}

void AppConfig::write(const QString &key, double value, bool syncAfter) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  group.writeEntry(entry, value);
  if (syncAfter) group.sync();
}

void AppConfig::write(const QString &key, const QString &value, bool syncAfter) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  group.writeEntry(entry, value);
  if (syncAfter) group.sync();
}

void AppConfig::write(const QString &key, const QStringList &value, bool syncAfter) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  group.writeEntry(entry, value);
  if (syncAfter) group.sync();
}

void AppConfig::write(const QString &key, const QByteArray &value, bool syncAfter) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  group.writeEntry(entry, value);
  if (syncAfter) group.sync();
}

void AppConfig::write(const QString &key, const QVariantMap &value, bool syncAfter) {
  const QString json =
      QString::fromUtf8(QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact));
  write(key, json, syncAfter);
}

void AppConfig::write(const QString &key, const QVariantList &value, bool syncAfter) {
  const QString json =
      QString::fromUtf8(QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact));
  write(key, json, syncAfter);
}

bool AppConfig::remove(const QString &key, bool syncAfter) {
  QString entry;
  KConfigGroup group = groupForKey(key, &entry);
  if (group.hasKey(entry)) {
    group.deleteEntry(entry);
  }
  return syncAfter ? group.sync() : true;
}

bool AppConfig::sync() {
  return config()->sync();
}

QString AppConfig::filePath() {
  if (!g_testConfigPath.isEmpty()) return g_testConfigPath;

  const QString configDir =
      QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
  return configDir + QStringLiteral("/kymusicrc");
}

QString AppConfig::legacyFilePath() {
  const QString configDir =
      QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
  return configDir + QStringLiteral("/KDE/kymusic.conf");
}

void AppConfig::setTestConfigPath(const QString &path) {
  g_testConfigPath = path;
  g_loadedPath.clear();
  g_config.reset();
}

void AppConfig::clearTestConfigPath() {
  setTestConfigPath(QString());
}

bool AppConfig::writeVariant(KConfigGroup &group, const QString &entry, const QVariant &value) {
  if (!value.isValid()) return false;

  const int typeId = value.typeId();
  switch (typeId) {
  case QMetaType::Bool:
    group.writeEntry(entry, value.toBool());
    return true;
  case QMetaType::Int:
    group.writeEntry(entry, value.toInt());
    return true;
  case QMetaType::UInt:
    group.writeEntry(entry, value.toUInt());
    return true;
  case QMetaType::LongLong:
    group.writeEntry(entry, value.toLongLong());
    return true;
  case QMetaType::ULongLong:
    group.writeEntry(entry, value.toULongLong());
    return true;
  case QMetaType::Double:
    group.writeEntry(entry, value.toDouble());
    return true;
  case QMetaType::Float:
    group.writeEntry(entry, static_cast<double>(value.toFloat()));
    return true;
  case QMetaType::QString:
    group.writeEntry(entry, value.toString());
    return true;
  case QMetaType::QStringList:
    group.writeEntry(entry, value.toStringList());
    return true;
  case QMetaType::QByteArray:
    group.writeEntry(entry, value.toByteArray());
    return true;
  case QMetaType::QVariantMap:
  case QMetaType::QVariantHash:
  case QMetaType::QVariantList: {
    const QString json =
        QString::fromUtf8(QJsonDocument::fromVariant(value).toJson(QJsonDocument::Compact));
    group.writeEntry(entry, json);
    return true;
  }
  default:
    break;
  }

  if (value.canConvert<QString>()) {
    group.writeEntry(entry, value.toString());
    return true;
  }

  return false;
}

AppConfig::MigrationResult AppConfig::migrateLegacy(QSettings &legacy, KConfig &target) {
  MigrationResult result;

  const QStringList keys = legacy.allKeys();
  result.total = keys.size();

  for (const QString &key : keys) {
    QString groupName;
    QString entry;
    if (!splitKey(key, &groupName, &entry)) {
      ++result.failed;
      continue;
    }

    KConfigGroup group(&target, groupName);
    if (group.hasKey(entry)) {
      ++result.existing;
      continue;
    }

    const QVariant value = legacy.value(key);
    if (!writeVariant(group, entry, value)) {
      ++result.failed;
      qWarning() << "AppConfig: не удалось перенести ключ настройки" << key;
      continue;
    }

    ++result.migrated;
  }

  return result;
}

void AppConfig::migrateLegacyIfNeeded() {
  if (read<bool>(QStringLiteral("migration/legacyDone"), false)) return;

  QSettings legacy(QStringLiteral("KDE"), QStringLiteral("kymusic"));
  if (legacy.allKeys().isEmpty()) return;

  KSharedConfig::Ptr target = config();
  const MigrationResult result = migrateLegacy(legacy, *target);
  const bool complete =
      result.failed == 0 && result.migrated + result.existing == result.total;

  if (!complete) {
    target->sync();
    qWarning() << "AppConfig: перенос старых настроек выполнен не полностью"
               << result.migrated << result.existing << result.failed << result.total;
    return;
  }

  // Отметка сохраняется тем же sync(), что и перенесённые настройки:
  // повторный запуск не должен возвращать ключи, удалённые приложением
  // (в первую очередь токен).
  KConfigGroup migration(target.data(), QStringLiteral("migration"));
  migration.writeEntry(QStringLiteral("legacyDone"), true);
  const bool synced = target->sync();

  if (!synced) {
    qWarning() << "AppConfig: не удалось сохранить перенесённые настройки";
    return;
  }

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
  const QString legacyFile = legacy.fileName();
  if (QFileInfo::exists(legacyFile)) {
    // Открытые копии секретов не должны оставаться в резервной копии.
    removeSecretKeys(legacy);
    const QString migratedFile = legacyFile + QStringLiteral(".migrated");
    QFile::remove(migratedFile);
    if (!QFile::rename(legacyFile, migratedFile)) {
      qWarning() << "AppConfig: не удалось переименовать старый файл настроек" << legacyFile;
    }
  }
#else
  // В реестре Windows и plist macOS отдельного файла для переименования нет.
  legacy.clear();
  legacy.sync();
#endif
}
