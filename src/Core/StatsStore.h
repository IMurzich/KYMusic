#pragma once

#include <QString>
#include <QVariantMap>

// Сохранённая статистика прослушивания.
struct SavedStats {
  bool valid = false;
  QVariantMap tracks;
  QVariantMap artists;
  QVariantMap days;
  int totalPlays = 0;
  qint64 totalPlayTimeMs = 0;
  QString firstRecordedDate;
};

// Статистика хранится отдельным JSON-файлом в каталоге данных, а не в
// kymusicrc: KConfig обрезает строку файла на 1,5 МБ, а карта треков
// растёт без ограничения и давно переваливает этот предел.
class StatsStore {
public:
  static SavedStats load();
  static void save(const SavedStats &stats);
  static void clear();
  static QString filePath();

  // Тесты: подменить путь к файлу статистики.
  static void setTestFilePath(const QString &path);
  static void clearTestFilePath();

private:
  static bool migrateFromConfig(SavedStats *stats);
};
