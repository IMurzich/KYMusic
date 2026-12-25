#pragma once

#include <QObject>
#include <QTimer>

// Позиция окна мини-плеера (группа [miniplayer] в kymusicrc).
//
// Запись в KConfig откладывается на короткий таймер: окно двигается
// часто, а sync() переписывает файл целиком. При закрытии приложения
// изменения досинхронизируются.
class MiniPlayerSettings : public QObject {
  Q_OBJECT

  Q_PROPERTY(int posX READ posX WRITE setPosX NOTIFY posXChanged)
  Q_PROPERTY(int posY READ posY WRITE setPosY NOTIFY posYChanged)

public:
  explicit MiniPlayerSettings(QObject *parent = nullptr);
  ~MiniPlayerSettings() override;

  int posX() const { return m_posX; }
  int posY() const { return m_posY; }

  void setPosX(int value);
  void setPosY(int value);

signals:
  void posXChanged();
  void posYChanged();

private:
  void scheduleSync();
  void flush();

  int m_posX = -1;
  int m_posY = -1;
  bool m_dirty = false;
  QTimer m_syncTimer;
};
