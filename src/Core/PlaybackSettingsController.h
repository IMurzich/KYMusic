#pragma once

#include <QObject>

class PlayerService;

// Настройки воспроизведения для интерфейса: перекрёстное затухание между
// треками и сохранение последней станции/волны, а также сессии «Моей волны».
//
// Само затухание делает PlayerService, контроллер только хранит выбор,
// применяет его и помнит между запусками.
class PlaybackSettingsController : public QObject {
  Q_OBJECT

  Q_PROPERTY(int crossfadeSeconds READ crossfadeSeconds WRITE setCrossfadeSeconds NOTIFY
                 crossfadeSecondsChanged)
  Q_PROPERTY(bool saveStationEnabled READ saveStationEnabled WRITE setSaveStationEnabled NOTIFY
                 saveStationEnabledChanged)

public:
  explicit PlaybackSettingsController(PlayerService *playerService, QObject *parent = nullptr);

  int crossfadeSeconds() const;

  void setCrossfadeSeconds(int seconds);

  bool saveStationEnabled() const;
  void setSaveStationEnabled(bool enabled);

signals:
  void crossfadeSecondsChanged();
  void saveStationEnabledChanged(bool enabled);

private:
  // Границы выбора: больше 12 секунд — это уже не переход между треками.
  static constexpr int kMaxCrossfadeSeconds = 12;

  PlayerService *m_playerService = nullptr;
  int m_crossfadeSeconds = 6;
  bool m_saveStationEnabled = true;
};
