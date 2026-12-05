#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QWindow>
#include <memory>

class AppController;
class PlaybackController;
class SleepTimerService;
class KdeAudioOutputManager;
class KStatusNotifierItem;
class QAction;
class QActionGroup;
class QMenu;

class KdeTrayController : public QObject {
  Q_OBJECT

public:
  explicit KdeTrayController(AppController *appController,
                             SleepTimerService *sleepTimerService = nullptr,
                             KdeAudioOutputManager *audioManager = nullptr,
                             QObject *parent = nullptr);
  ~KdeTrayController() override;

  void setWindow(QWindow *window);

public slots:
  void toggleWindow();
  void showWindow();
  void hideWindow();
  void toggleMiniPlayer();

private slots:
  void onPlaybackStateChanged();
  void onCurrentTrackChanged();
  void onTogglePlayPause();
  void onScrollRequested(int delta, Qt::Orientation orientation);
  void onUpdateProgressTick();
  void rebuildMenu();
  void updateAudioOutputsSubmenu();
  void updateSleepTimerSubmenu();

private:
  void setupMenu();
  void updateTrayInfo();
  void renderTrayIcon();

  AppController *m_appController = nullptr;
  PlaybackController *m_playbackController = nullptr;
  SleepTimerService *m_sleepTimerService = nullptr;
  KdeAudioOutputManager *m_audioManager = nullptr;

  QPointer<QWindow> m_window;
  KStatusNotifierItem *m_trayItem = nullptr;
  QMenu *m_menu = nullptr;

  // Меню
  QAction *m_titleAction = nullptr;
  QAction *m_playPauseAction = nullptr;
  QAction *m_nextAction = nullptr;
  QAction *m_prevAction = nullptr;
  QAction *m_likeAction = nullptr;
  QAction *m_dislikeAction = nullptr;
  QAction *m_toggleWindowAction = nullptr;
  QAction *m_toggleMiniPlayerAction = nullptr;

  QMenu *m_waveMenu = nullptr;
  QMenu *m_audioOutputsMenu = nullptr;
  QActionGroup *m_audioOutputsGroup = nullptr;
  QMenu *m_sleepTimerMenu = nullptr;
  QActionGroup *m_sleepTimerGroup = nullptr;

  QTimer m_progressTimer;
};
