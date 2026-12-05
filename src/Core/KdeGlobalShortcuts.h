#pragma once

#include <QObject>

class AppController;
class QAction;

class KdeGlobalShortcuts : public QObject {
  Q_OBJECT

public:
  explicit KdeGlobalShortcuts(AppController *appController, QObject *parent = nullptr);
  ~KdeGlobalShortcuts() override;

private slots:
  void onLikeTriggered();
  void onDislikeTriggered();
  void onToggleMiniPlayerTriggered();

private:
  void setupShortcuts();

  AppController *m_appController = nullptr;
  QAction *m_likeAction = nullptr;
  QAction *m_dislikeAction = nullptr;
  QAction *m_toggleMiniPlayerAction = nullptr;
};
