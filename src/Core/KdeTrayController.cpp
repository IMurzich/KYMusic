#include "KdeTrayController.h"

#include "AppController.h"
#include "KdeAudioOutputManager.h"
#include "SleepTimerService.h"
#include "StationsController.h"
#include "UiSettings.h"
#include "../Playback/PlaybackController.h"
#include "../Player/PlayerService.h"

#include <KStatusNotifierItem>
#if defined(HAVE_KF6_COLORSCHEME)
#include <KColorScheme>
#endif

#include <QAction>
#include <QActionGroup>
#include <QAudioDevice>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QStandardPaths>

#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#endif

namespace {

QIcon resolveTrayIcon() {
  QIcon icon(QStringLiteral(":/kymusic-tray-symbolic.svg"));
  if (icon.isNull()) {
    icon = QIcon(QStringLiteral(":/qt/qml/YaMusic/kymusic-tray-symbolic.svg"));
  }
  if (icon.isNull() && QIcon::hasThemeIcon(QStringLiteral("kymusic-tray-symbolic"))) {
    icon = QIcon::fromTheme(QStringLiteral("kymusic-tray-symbolic"));
  }
  if (icon.isNull()) {
    icon = QIcon(QStringLiteral(":/kymusic.svg"));
  }
  if (icon.isNull()) {
    icon = QIcon(QStringLiteral(":/qt/qml/YaMusic/kymusic.svg"));
  }
  if (icon.isNull() && QIcon::hasThemeIcon(QStringLiteral("kymusic"))) {
    icon = QIcon::fromTheme(QStringLiteral("kymusic"));
  }
  if (icon.isNull() && QIcon::hasThemeIcon(QStringLiteral("multimedia-player"))) {
    icon = QIcon::fromTheme(QStringLiteral("multimedia-player"));
  }
  if (icon.isNull()) {
    icon = QIcon::fromTheme(QStringLiteral("audio-x-generic"));
  }
  return icon;
}

QIcon resolveAppIcon() {
  QIcon icon(QStringLiteral(":/kymusic.svg"));
  if (icon.isNull()) {
    icon = QIcon(QStringLiteral(":/qt/qml/YaMusic/kymusic.svg"));
  }
  if (icon.isNull()) {
    icon = QIcon(QStringLiteral(":/YaMusic.svg"));
  }
  if (icon.isNull() && QIcon::hasThemeIcon(QStringLiteral("kymusic"))) {
    icon = QIcon::fromTheme(QStringLiteral("kymusic"));
  }
  if (icon.isNull() && QIcon::hasThemeIcon(QStringLiteral("yamusic"))) {
    icon = QIcon::fromTheme(QStringLiteral("yamusic"));
  }
  if (icon.isNull() && QIcon::hasThemeIcon(QStringLiteral("multimedia-player"))) {
    icon = QIcon::fromTheme(QStringLiteral("multimedia-player"));
  }
  if (icon.isNull()) {
    icon = QIcon::fromTheme(QStringLiteral("audio-x-generic"));
  }
  return icon;
}

} // namespace

KdeTrayController::KdeTrayController(AppController *appController,
                                     SleepTimerService *sleepTimerService,
                                     KdeAudioOutputManager *audioManager,
                                     QObject *parent)
    : QObject(parent),
      m_appController(appController),
      m_playbackController(appController ? appController->playbackController() : nullptr),
      m_sleepTimerService(sleepTimerService),
      m_audioManager(audioManager) {
  m_trayItem = new KStatusNotifierItem(this);
  m_trayItem->setCategory(KStatusNotifierItem::ApplicationStatus);
  m_trayItem->setTitle(QStringLiteral("KYMusic"));
  m_trayItem->setStandardActionsEnabled(false);
  m_trayItem->setStatus(KStatusNotifierItem::Active);

  setupMenu();
  renderTrayIcon();
  updateTrayInfo();

  if (m_playbackController) {
    connect(m_playbackController, &PlaybackController::stateChanged, this,
            &KdeTrayController::onPlaybackStateChanged);
    connect(m_playbackController, &PlaybackController::currentTrackChanged, this,
            &KdeTrayController::onCurrentTrackChanged);
  }

  if (m_appController) {
    connect(m_appController, &AppController::currentTrackChanged, this,
            &KdeTrayController::onCurrentTrackChanged);
    connect(m_appController, &AppController::playingChanged, this,
            &KdeTrayController::onPlaybackStateChanged);
    if (m_appController->uiSettings()) {
      connect(m_appController->uiSettings(), &UiSettings::trayShowCoverChanged, this,
              &KdeTrayController::renderTrayIcon);
    }
  }

  if (m_audioManager) {
    connect(m_audioManager, &KdeAudioOutputManager::audioOutputsUpdated, this,
            &KdeTrayController::updateAudioOutputsSubmenu);
  }

  if (m_sleepTimerService) {
    connect(m_sleepTimerService, &SleepTimerService::statusTextChanged, this,
            &KdeTrayController::updateSleepTimerSubmenu);
    connect(m_sleepTimerService, &SleepTimerService::modeChanged, this,
            &KdeTrayController::updateSleepTimerSubmenu);
  }

  // Левый клик — показать/скрыть окно
  connect(m_trayItem, &KStatusNotifierItem::activateRequested, this,
          [this](bool /*active*/, const QPoint & /*pos*/) { toggleWindow(); });

  // Средний клик колесом мыши — Play/Pause
  connect(m_trayItem, &KStatusNotifierItem::secondaryActivateRequested, this,
          &KdeTrayController::onTogglePlayPause);

  // Прокрутка колеса мыши по иконке трея — громкость с шагом 5% и вызовом Plasma OSD
  connect(m_trayItem, &KStatusNotifierItem::scrollRequested, this,
          &KdeTrayController::onScrollRequested);

  // Таймер прогресса (раз в секунду во время воспроизведения)
  m_progressTimer.setInterval(1000);
  connect(&m_progressTimer, &QTimer::timeout, this, &KdeTrayController::onUpdateProgressTick);
  if (m_appController && m_appController->isPlaying()) {
    m_progressTimer.start();
  }
}

KdeTrayController::~KdeTrayController() = default;

void KdeTrayController::setWindow(QWindow *window) {
  m_window = window;
}

void KdeTrayController::setupMenu() {
  m_menu = m_trayItem->contextMenu();
  if (!m_menu) {
    m_menu = new QMenu();
    m_trayItem->setContextMenu(m_menu);
  } else {
    m_menu->clear();
  }

  connect(m_menu, &QMenu::aboutToShow, this, &KdeTrayController::rebuildMenu);

  // 1. Заголовок текущего трека (информационная плашка)
  m_titleAction = m_menu->addAction(QStringLiteral("KYMusic"));
  m_titleAction->setEnabled(false);
  QFont boldFont = m_titleAction->font();
  boldFont.setBold(true);
  m_titleAction->setFont(boldFont);

  m_menu->addSeparator();

  // 2. Основные элементы управления
  m_playPauseAction = m_menu->addAction(
      QIcon::fromTheme(QStringLiteral("media-playback-start")),
      tr("Воспроизвести"), this, &KdeTrayController::onTogglePlayPause);

  m_nextAction = m_menu->addAction(
      QIcon::fromTheme(QStringLiteral("media-skip-forward")),
      tr("Следующий трек"), this, [this]() {
        if (m_appController) m_appController->next();
      });

  m_prevAction = m_menu->addAction(
      QIcon::fromTheme(QStringLiteral("media-skip-backward")),
      tr("Предыдущий трек"), this, [this]() {
        if (m_appController) m_appController->previous();
      });

  m_menu->addSeparator();

  // 3. Быстрый лайк и дизлайк
  m_likeAction = m_menu->addAction(
      QIcon::fromTheme(QStringLiteral("love")),
      tr("Мне нравится"), this, [this]() {
        if (!m_appController) return;
        const QString trackId = m_appController->currentTrackId();
        if (!trackId.isEmpty()) {
          m_appController->toggleLike(trackId, !m_appController->currentTrackLiked());
          updateTrayInfo();
        }
      });

  m_dislikeAction = m_menu->addAction(
      QIcon::fromTheme(QStringLiteral("action-unavailable")),
      tr("Не нравится (дизлайк)"), this, [this]() {
        if (!m_appController) return;
        const QString trackId = m_appController->currentTrackId();
        if (!trackId.isEmpty()) {
          m_appController->toggleDislike(trackId, true);
          m_appController->next();
          updateTrayInfo();
        }
      });

  m_menu->addSeparator();

  // 4. Подменю «Характер «Моей волны»»
  m_waveMenu = m_menu->addMenu(QIcon::fromTheme(QStringLiteral("media-playlist-shuffle")),
                               tr("Характер «Моей волны»"));
  {
    m_waveMenu->addAction(QIcon::fromTheme(QStringLiteral("favorite")), tr("Обычная («Моя волна»)"), this, [this]() {
      if (m_appController) m_appController->ensureMyWaveLoaded();
    });
    m_waveMenu->addSeparator();
    m_waveMenu->addAction(tr("⚡ Бодрое"), this, [this]() {
      if (m_appController && m_appController->stationsController())
        m_appController->stationsController()->playStation(QStringLiteral("mood"), QStringLiteral("energetic"), tr("Бодрое"));
    });
    m_waveMenu->addAction(tr("☕ Спокойное"), this, [this]() {
      if (m_appController && m_appController->stationsController())
        m_appController->stationsController()->playStation(QStringLiteral("mood"), QStringLiteral("calm"), tr("Спокойное"));
    });
    m_waveMenu->addAction(tr("✨ Весёлое"), this, [this]() {
      if (m_appController && m_appController->stationsController())
        m_appController->stationsController()->playStation(QStringLiteral("mood"), QStringLiteral("happy"), tr("Весёлое"));
    });
    m_waveMenu->addAction(tr("🌧️ Грустное"), this, [this]() {
      if (m_appController && m_appController->stationsController())
        m_appController->stationsController()->playStation(QStringLiteral("mood"), QStringLiteral("sad"), tr("Грустное"));
    });
    m_waveMenu->addSeparator();
    m_waveMenu->addAction(tr("❤️ Любимое"), this, [this]() {
      if (m_appController && m_appController->stationsController())
        m_appController->stationsController()->playStation(QStringLiteral("diversity"), QStringLiteral("favorite"), tr("Любимое"));
    });
    m_waveMenu->addAction(tr("🔍 Незнакомое"), this, [this]() {
      if (m_appController && m_appController->stationsController())
        m_appController->stationsController()->playStation(QStringLiteral("diversity"), QStringLiteral("discover"), tr("Незнакомое"));
    });
    m_waveMenu->addAction(tr("🔥 Популярное"), this, [this]() {
      if (m_appController && m_appController->stationsController())
        m_appController->stationsController()->playStation(QStringLiteral("diversity"), QStringLiteral("popular"), tr("Популярное"));
    });
  }

  // 5. Подменю «Аудиовыход»
  m_audioOutputsMenu = m_menu->addMenu(QIcon::fromTheme(QStringLiteral("audio-card")),
                                       tr("Аудиовыход"));
  m_audioOutputsGroup = new QActionGroup(this);
  m_audioOutputsGroup->setExclusive(true);
  updateAudioOutputsSubmenu();

  // 6. Подменю «Таймер сна»
  m_sleepTimerMenu = m_menu->addMenu(QIcon::fromTheme(QStringLiteral("alarm-clock")),
                                     tr("Таймер сна"));
  m_sleepTimerGroup = new QActionGroup(this);
  m_sleepTimerGroup->setExclusive(true);
  updateSleepTimerSubmenu();

  m_menu->addSeparator();

  // 7. Показать / Скрыть окно и Мини-плеер
  m_toggleWindowAction = m_menu->addAction(
      QIcon::fromTheme(QStringLiteral("window")),
      tr("Показать / Скрыть окно"), this, &KdeTrayController::toggleWindow);

  m_toggleMiniPlayerAction = m_menu->addAction(
      QIcon::fromTheme(QStringLiteral("view-restore")),
      tr("Мини-плеер"), this, &KdeTrayController::toggleMiniPlayer);

  m_menu->addSeparator();

  // 8. Выход
  m_menu->addAction(
      QIcon::fromTheme(QStringLiteral("application-exit")),
      tr("Выход"), qApp, &QCoreApplication::quit);
}

void KdeTrayController::rebuildMenu() {
  updateTrayInfo();
  updateAudioOutputsSubmenu();
  updateSleepTimerSubmenu();
}

void KdeTrayController::updateAudioOutputsSubmenu() {
  if (!m_audioOutputsMenu || !m_audioManager) return;

  m_audioOutputsMenu->clear();
  qDeleteAll(m_audioOutputsGroup->actions());

  const auto devices = m_audioManager->availableDevices();
  const QByteArray preferredId = m_audioManager->preferredDeviceId();

  bool preferredAvailable = false;
  for (const auto &dev : devices) {
    if (dev.id() == preferredId) {
      preferredAvailable = true;
      break;
    }
  }

  QAction *defaultAct = m_audioOutputsMenu->addAction(tr("Системное по умолчанию"));
  defaultAct->setCheckable(true);
  defaultAct->setActionGroup(m_audioOutputsGroup);
  defaultAct->setChecked(preferredId.isEmpty() || !preferredAvailable);
  connect(defaultAct, &QAction::triggered, this, [this]() {
    if (m_audioManager) {
      m_audioManager->useSystemDefaultDevice();
    }
  });

  if (!devices.isEmpty()) {
    m_audioOutputsMenu->addSeparator();
  }

  for (const auto &dev : devices) {
    QAction *act = m_audioOutputsMenu->addAction(dev.description());
    act->setCheckable(true);
    act->setActionGroup(m_audioOutputsGroup);
    act->setChecked(!preferredId.isEmpty() && dev.id() == preferredId);

    const QByteArray devId = dev.id();
    connect(act, &QAction::triggered, this, [this, devId]() {
      if (m_audioManager) {
        m_audioManager->setDeviceById(devId);
      }
    });
  }

  if (devices.isEmpty()) {
    QAction *act = m_audioOutputsMenu->addAction(tr("Устройства не найдены"));
    act->setEnabled(false);
  }
}

void KdeTrayController::updateSleepTimerSubmenu() {
  if (!m_sleepTimerMenu) return;

  m_sleepTimerMenu->clear();
  qDeleteAll(m_sleepTimerGroup->actions());

  const bool isActive = m_sleepTimerService && m_sleepTimerService->isActive();
  const int currentMode = m_sleepTimerService ? static_cast<int>(m_sleepTimerService->mode()) : 0;

  QString menuTitle = tr("Таймер сна");
  if (isActive && m_sleepTimerService) {
    menuTitle += QStringLiteral(" (%1)").arg(m_sleepTimerService->statusText());
  }
  m_sleepTimerMenu->setTitle(menuTitle);

  auto addTimerOption = [this, currentMode](const QString &title, int minutes, bool isEndOfTrack = false) {
    QAction *act = m_sleepTimerMenu->addAction(title);
    act->setCheckable(true);
    act->setActionGroup(m_sleepTimerGroup);

    const int modeVal = isEndOfTrack ? -2 : minutes;
    if (currentMode == modeVal) {
      act->setChecked(true);
    }

    connect(act, &QAction::triggered, this, [this, minutes, isEndOfTrack]() {
      if (!m_sleepTimerService) return;
      if (isEndOfTrack) {
        m_sleepTimerService->startEndOfTrackTimer();
      } else if (minutes == 0) {
        m_sleepTimerService->stopTimer();
      } else {
        m_sleepTimerService->startTimer(minutes);
      }
      updateSleepTimerSubmenu();
    });
  };

  addTimerOption(tr("Выключен"), 0);
  m_sleepTimerMenu->addSeparator();
  addTimerOption(tr("15 минут"), 15);
  addTimerOption(tr("30 минут"), 30);
  addTimerOption(tr("45 минут"), 45);
  addTimerOption(tr("60 минут"), 60);
  m_sleepTimerMenu->addSeparator();
  addTimerOption(tr("До конца трека"), 0, true);
}

void KdeTrayController::toggleWindow() {
  if (!m_window) return;

  if (m_window->isVisible()) {
    m_window->hide();
  } else {
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
  }
}

void KdeTrayController::showWindow() {
  if (m_window) {
    m_window->show();
    m_window->raise();
    m_window->requestActivate();
  }
}

void KdeTrayController::hideWindow() {
  if (m_window) {
    m_window->hide();
  }
}

void KdeTrayController::toggleMiniPlayer() {
  if (m_appController) {
    m_appController->requestToggleMiniPlayer();
  }
}

void KdeTrayController::onTogglePlayPause() {
  if (!m_appController) return;

  if (m_appController->isPlaying()) {
    m_appController->pause();
  } else {
    m_appController->play();
  }
}

void KdeTrayController::onScrollRequested(int delta, Qt::Orientation /*orientation*/) {
  if (!m_appController) return;

  const float currentVol = m_appController->volume();
  const float step = (delta > 0) ? 0.05f : -0.05f;
  const float newVol = qBound(0.0f, currentVol + step, 1.0f);
  m_appController->setVolume(newVol);

  const int percent = qRound(newVol * 100.0f);

#if !defined(Q_OS_ANDROID) && defined(Q_OS_LINUX)
  QDBusMessage msg = QDBusMessage::createMethodCall(
      QStringLiteral("org.kde.plasmashell"),
      QStringLiteral("/org/kde/osdService"),
      QStringLiteral("org.kde.osdService"),
      QStringLiteral("mediaPlayerVolumeChanged"));
  msg << percent << QStringLiteral("KYMusic") << QStringLiteral("kymusic");
  QDBusConnection::sessionBus().send(msg);
#endif
}

void KdeTrayController::onPlaybackStateChanged() {
  const bool isPlaying = m_appController ? m_appController->isPlaying() : false;
  if (isPlaying) {
    if (!m_progressTimer.isActive()) m_progressTimer.start();
  } else {
    m_progressTimer.stop();
  }

  updateTrayInfo();
  renderTrayIcon();
}

void KdeTrayController::onCurrentTrackChanged() {
  updateTrayInfo();
  renderTrayIcon();
}

void KdeTrayController::onUpdateProgressTick() {
  renderTrayIcon();
}

void KdeTrayController::updateTrayInfo() {
  if (!m_appController) return;

  const bool isPlaying = m_appController->isPlaying();
  if (m_playPauseAction) {
    if (isPlaying) {
      m_playPauseAction->setText(tr("Пауза"));
      m_playPauseAction->setIcon(QIcon::fromTheme(QStringLiteral("media-playback-pause")));
    } else {
      m_playPauseAction->setText(tr("Воспроизвести"));
      m_playPauseAction->setIcon(QIcon::fromTheme(QStringLiteral("media-playback-start")));
    }
  }

  const QString trackTitle = m_appController->currentTrackTitle();
  const QString artistName = m_appController->currentTrackArtist();
  const QString trackId = m_appController->currentTrackId();

  if (m_titleAction) {
    if (!trackTitle.isEmpty()) {
      m_titleAction->setText(QStringLiteral("%1 — %2").arg(trackTitle, artistName));
    } else {
      m_titleAction->setText(QStringLiteral("KYMusic"));
    }
  }

  if (m_likeAction) {
    const bool isLiked = m_appController->currentTrackLiked();
    m_likeAction->setChecked(isLiked);
    if (isLiked) {
      m_likeAction->setText(tr("В любимых (снять лайк)"));
      m_likeAction->setIcon(QIcon::fromTheme(QStringLiteral("emblem-favorite")));
    } else {
      m_likeAction->setText(tr("Мне нравится"));
      m_likeAction->setIcon(QIcon::fromTheme(QStringLiteral("love")));
    }
    m_likeAction->setEnabled(!trackId.isEmpty());
  }

  if (m_dislikeAction) {
    m_dislikeAction->setEnabled(!trackId.isEmpty());
  }

  QString tooltipSub;
  if (!trackTitle.isEmpty()) {
    if (!artistName.isEmpty()) {
      tooltipSub = QStringLiteral("%1 — %2").arg(trackTitle, artistName);
    } else {
      tooltipSub = trackTitle;
    }
  } else {
    tooltipSub = isPlaying ? tr("Воспроизведение") : tr("Остановлено");
  }

  const QIcon appIcon = resolveAppIcon();
  if (!appIcon.isNull()) {
    m_trayItem->setToolTip(appIcon, QStringLiteral("KYMusic"), tooltipSub);
  } else {
    m_trayItem->setToolTip(QStringLiteral("multimedia-player"), QStringLiteral("KYMusic"), tooltipSub);
  }
}

void KdeTrayController::renderTrayIcon() {
  if (!m_appController) return;

  const int iconSize = 64;
  QPixmap pixmap(iconSize, iconSize);
  pixmap.fill(Qt::transparent);

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing, true);
  painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

  const QString trackId = m_appController->currentTrackId();
  const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/covers");
  const QString coverPath = cacheDir + QStringLiteral("/") + trackId + QStringLiteral(".jpg");

  QImage coverImage;
  const bool showCover =
      m_appController->uiSettings() ? m_appController->uiSettings()->trayShowCover() : true;
  if (showCover && !trackId.isEmpty() && QFile::exists(coverPath)) {
    coverImage.load(coverPath);
  }

  const QRectF contentRect(7.0, 7.0, 50.0, 50.0);

  if (!coverImage.isNull()) {
    QPainterPath clip;
    clip.addRoundedRect(contentRect, 10.0, 10.0);
    painter.save();
    painter.setClipPath(clip);
    painter.drawImage(contentRect, coverImage);
    painter.restore();
  } else {
    const QIcon baseIcon = resolveTrayIcon();
    const QPixmap basePix = baseIcon.pixmap(44, 44);
    painter.drawPixmap(10, 10, basePix);
  }

  // Тонкое кольцо прогресса в акцентном цвете KColorScheme
#if defined(HAVE_KF6_COLORSCHEME)
  KColorScheme scheme(QPalette::Active, KColorScheme::Selection);
  const QColor accentColor = scheme.background().color();
#else
  const QColor accentColor = QGuiApplication::palette().color(QPalette::Highlight);
#endif

  const qint64 pos = m_appController->position();
  const qint64 dur = m_appController->duration();
  const double progress = (dur > 0) ? qBound(0.0, static_cast<double>(pos) / static_cast<double>(dur), 1.0) : 0.0;

  const QRectF ringRect(3.0, 3.0, 58.0, 58.0);

  // Полупрозрачная подложка кольца
  painter.setPen(QPen(QColor(accentColor.red(), accentColor.green(), accentColor.blue(), 55), 2.5));
  painter.drawEllipse(ringRect);

  // Дуга прогресса
  if (progress > 0.001) {
    painter.setPen(QPen(accentColor, 2.5, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(ringRect, 90 * 16, -static_cast<int>(progress * 360.0 * 16.0));
  }

  // Аккуратный бейдж статуса Play/Pause в правом нижнем углу
  const QRectF badgeRect(41.0, 41.0, 21.0, 21.0);
  painter.setPen(QPen(QColor(0, 0, 0, 100), 1.0));
  painter.setBrush(QColor(22, 22, 26, 235));
  painter.drawEllipse(badgeRect);

  const bool isPlaying = m_appController->isPlaying();
  painter.setPen(Qt::NoPen);
  painter.setBrush(Qt::white);

  if (isPlaying) {
    // Две аккуратные полоски Pause
    painter.drawRoundedRect(QRectF(47.5, 46.5, 2.5, 10.0), 1.0, 1.0);
    painter.drawRoundedRect(QRectF(53.0, 46.5, 2.5, 10.0), 1.0, 1.0);
  } else {
    // Треугольник Play
    QPainterPath playTriangle;
    playTriangle.moveTo(49.0, 46.0);
    playTriangle.lineTo(57.0, 51.5);
    playTriangle.lineTo(49.0, 57.0);
    playTriangle.closeSubpath();
    painter.drawPath(playTriangle);
  }

  painter.end();
  m_trayItem->setIconByPixmap(QIcon(pixmap));
}
