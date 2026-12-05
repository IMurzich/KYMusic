#include "KdeAudioOutputManager.h"

#include "../Playback/PlaybackController.h"
#include "../Player/PlayerService.h"

#include <QAudioDevice>
#include <QMediaDevices>

KdeAudioOutputManager::KdeAudioOutputManager(PlaybackController *playbackController,
                                             PlayerService *playerService,
                                             QObject *parent)
    : QObject(parent),
      m_playbackController(playbackController),
      m_playerService(playerService),
      m_mediaDevices(new QMediaDevices(this)) {
  Q_ASSERT(m_playbackController != nullptr);
  Q_ASSERT(m_playerService != nullptr);

  const QAudioDevice defaultDevice = QMediaDevices::defaultAudioOutput();
  if (!defaultDevice.isNull()) {
    m_activeDeviceId = defaultDevice.id();
    m_activeDeviceDescription = defaultDevice.description();
    m_hasInitialDevice = true;
  }

  connect(m_mediaDevices, &QMediaDevices::audioOutputsChanged, this,
          &KdeAudioOutputManager::onAudioOutputsChanged);
}

KdeAudioOutputManager::~KdeAudioOutputManager() = default;

QList<QAudioDevice> KdeAudioOutputManager::availableDevices() const {
  return QMediaDevices::audioOutputs();
}

QList<QString> KdeAudioOutputManager::availableDeviceNames() const {
  QList<QString> names;
  const auto devices = availableDevices();
  for (const auto &dev : devices) {
    names.append(dev.description());
  }
  return names;
}

QAudioDevice KdeAudioOutputManager::currentDevice() const {
  const auto devices = availableDevices();
  for (const auto &dev : devices) {
    if (dev.id() == m_activeDeviceId) {
      return dev;
    }
  }
  return QMediaDevices::defaultAudioOutput();
}

QString KdeAudioOutputManager::currentDeviceDescription() const {
  return m_activeDeviceDescription.isEmpty()
             ? QMediaDevices::defaultAudioOutput().description()
             : m_activeDeviceDescription;
}

QByteArray KdeAudioOutputManager::currentDeviceId() const {
  return m_activeDeviceId;
}

void KdeAudioOutputManager::setDevice(const QAudioDevice &device) {
  if (device.isNull()) {
    return;
  }

  m_activeDeviceId = device.id();
  m_activeDeviceDescription = device.description();
  m_hasInitialDevice = true;

  if (m_playerService) {
    m_playerService->setAudioDevice(device);
  }

  emit currentDeviceChanged();
  emit audioOutputsUpdated();
}

void KdeAudioOutputManager::setDeviceById(const QByteArray &id) {
  const auto devices = availableDevices();
  for (const auto &dev : devices) {
    if (dev.id() == id) {
      setDevice(dev);
      return;
    }
  }
}

void KdeAudioOutputManager::setDeviceByName(const QString &description) {
  const auto devices = availableDevices();
  for (const auto &dev : devices) {
    if (dev.description() == description) {
      setDevice(dev);
      return;
    }
  }
}

void KdeAudioOutputManager::setDeviceByIndex(int index) {
  const auto devices = availableDevices();
  if (index >= 0 && index < devices.size()) {
    setDevice(devices.at(index));
  }
}

void KdeAudioOutputManager::onAudioOutputsChanged() {
  const auto devices = availableDevices();
  bool activeStillPresent = false;

  for (const auto &dev : devices) {
    if (dev.id() == m_activeDeviceId) {
      activeStillPresent = true;
      break;
    }
  }

  // Если активное устройство пропало (отключили наушники или BT-гарнитуру)
  if (m_hasInitialDevice && !activeStillPresent) {
    if (m_playbackController &&
        m_playbackController->state() == PlaybackController::Playing) {
      m_playbackController->pause();
    }
    emit headphonesDisconnected();

    // Автоматически переходим на дефолтное оставшееся устройство
    const QAudioDevice newDefault = QMediaDevices::defaultAudioOutput();
    if (!newDefault.isNull()) {
      setDevice(newDefault);
    }
  }

  emit audioOutputsUpdated();
}
