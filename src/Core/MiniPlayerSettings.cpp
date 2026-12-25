#include "MiniPlayerSettings.h"

#include "AppConfig.h"

#include <QCoreApplication>

namespace {
constexpr int kSyncDelayMs = 500;
}

MiniPlayerSettings::MiniPlayerSettings(QObject *parent) : QObject(parent) {
  m_posX = AppConfig::read<int>(QStringLiteral("miniplayer/posX"), -1);
  m_posY = AppConfig::read<int>(QStringLiteral("miniplayer/posY"), -1);

  m_syncTimer.setSingleShot(true);
  m_syncTimer.setInterval(kSyncDelayMs);
  connect(&m_syncTimer, &QTimer::timeout, this, &MiniPlayerSettings::flush);

  if (QCoreApplication::instance() != nullptr) {
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this,
            &MiniPlayerSettings::flush);
  }
}

MiniPlayerSettings::~MiniPlayerSettings() {
  flush();
}

void MiniPlayerSettings::setPosX(int value) {
  if (m_posX == value) return;
  m_posX = value;
  AppConfig::write(QStringLiteral("miniplayer/posX"), value, false);
  scheduleSync();
  emit posXChanged();
}

void MiniPlayerSettings::setPosY(int value) {
  if (m_posY == value) return;
  m_posY = value;
  AppConfig::write(QStringLiteral("miniplayer/posY"), value, false);
  scheduleSync();
  emit posYChanged();
}

void MiniPlayerSettings::scheduleSync() {
  m_dirty = true;
  m_syncTimer.start();
}

void MiniPlayerSettings::flush() {
  if (!m_dirty) return;
  m_dirty = false;
  m_syncTimer.stop();
  AppConfig::sync();
}
