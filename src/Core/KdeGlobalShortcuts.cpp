#include "KdeGlobalShortcuts.h"

#include "AppController.h"

#include <QAction>
#include <QKeySequence>

#if !defined(Q_OS_ANDROID) && defined(HAVE_KF6_GLOBALACCEL)
#include <KGlobalAccel>
#endif

KdeGlobalShortcuts::KdeGlobalShortcuts(AppController *appController, QObject *parent)
    : QObject(parent), m_appController(appController) {
  Q_ASSERT(m_appController != nullptr);
  setupShortcuts();
}

KdeGlobalShortcuts::~KdeGlobalShortcuts() = default;

void KdeGlobalShortcuts::setupShortcuts() {
#if !defined(Q_OS_ANDROID) && defined(HAVE_KF6_GLOBALACCEL)
  // 1. Быстрый лайк текущего трека
  m_likeAction = new QAction(tr("Лайк текущего трека"), this);
  m_likeAction->setObjectName(QStringLiteral("like_track"));
  KGlobalAccel::setGlobalShortcut(m_likeAction, QKeySequence(Qt::META | Qt::Key_L));
  connect(m_likeAction, &QAction::triggered, this, &KdeGlobalShortcuts::onLikeTriggered);

  // 2. Дизлайк и немедленный пропуск трека
  m_dislikeAction = new QAction(tr("Дизлайк и пропуск трека"), this);
  m_dislikeAction->setObjectName(QStringLiteral("dislike_and_skip"));
  KGlobalAccel::setGlobalShortcut(m_dislikeAction, QKeySequence(Qt::META | Qt::Key_D));
  connect(m_dislikeAction, &QAction::triggered, this, &KdeGlobalShortcuts::onDislikeTriggered);

  // 3. Показать / скрыть плавающий мини-плеер
  m_toggleMiniPlayerAction = new QAction(tr("Показать или скрыть мини-плеер"), this);
  m_toggleMiniPlayerAction->setObjectName(QStringLiteral("toggle_mini_player"));
  KGlobalAccel::setGlobalShortcut(m_toggleMiniPlayerAction, QKeySequence(Qt::META | Qt::Key_M));
  connect(m_toggleMiniPlayerAction, &QAction::triggered, this,
          &KdeGlobalShortcuts::onToggleMiniPlayerTriggered);
#endif
}

void KdeGlobalShortcuts::onLikeTriggered() {
  if (!m_appController) return;
  const QString trackId = m_appController->currentTrackId();
  if (trackId.isEmpty()) return;
  const bool isLiked = m_appController->currentTrackLiked();
  m_appController->toggleLike(trackId, !isLiked);
}

void KdeGlobalShortcuts::onDislikeTriggered() {
  if (!m_appController) return;
  const QString trackId = m_appController->currentTrackId();
  if (trackId.isEmpty()) return;
  m_appController->toggleDislike(trackId, true);
  m_appController->next();
}

void KdeGlobalShortcuts::onToggleMiniPlayerTriggered() {
  if (!m_appController) return;
  m_appController->requestToggleMiniPlayer();
}
