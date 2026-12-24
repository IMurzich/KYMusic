#include "KdeAudioOutputManager.h"

#include "../Playback/PlaybackController.h"
#include "../Player/AudioOutputPolicy.h"
#include "../Player/PlayerService.h"

#include <QAudioDevice>
#include <QMediaDevices>
#include <QSettings>

namespace {

constexpr auto kAudioOutputDeviceKey = "playback/audioOutputDeviceId";

} // namespace

KdeAudioOutputManager::KdeAudioOutputManager(PlaybackController *playbackController,
                                             PlayerService *playerService,
                                             QObject *parent)
    : QObject(parent),
      m_playbackController(playbackController),
      m_playerService(playerService),
      m_mediaDevices(new QMediaDevices(this)) {
  Q_ASSERT(m_playbackController != nullptr);
  Q_ASSERT(m_playerService != nullptr);

  QSettings settings;
  const QString encodedId =
      settings.value(QString::fromLatin1(kAudioOutputDeviceKey), QString()).toString();

  connect(m_playerService, &PlayerService::audioOutputsChanged, this,
          &KdeAudioOutputManager::onPlayerAudioOutputsChanged);
  connect(m_playerService, &PlayerService::audioDeviceChanged, this,
          &KdeAudioOutputManager::onPlayerAudioDeviceChanged);
  connect(m_mediaDevices, &QMediaDevices::audioOutputsChanged, this,
          &KdeAudioOutputManager::onAudioOutputsChanged);

  m_playerService->setPreferredAudioOutput(Playback::decodeAudioOutputId(encodedId));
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
  if (m_playerService) {
    const QAudioDevice device = m_playerService->audioDevice();
    if (!device.isNull()) return device;
  }

  return QMediaDevices::defaultAudioOutput();
}

QString KdeAudioOutputManager::currentDeviceDescription() const {
  const QAudioDevice device = currentDevice();
  return device.isNull() ? QString() : device.description();
}

QByteArray KdeAudioOutputManager::currentDeviceId() const {
  return m_playerService ? m_playerService->audioDevice().id() : QByteArray();
}

QByteArray KdeAudioOutputManager::preferredDeviceId() const {
  return m_playerService ? m_playerService->preferredAudioOutputId() : QByteArray();
}

void KdeAudioOutputManager::setDevice(const QAudioDevice &device) {
  if (device.isNull()) return;

  applyPreferredDevice(device.id());
}

void KdeAudioOutputManager::setDeviceById(const QByteArray &id) {
  if (!hasDevice(id)) return;

  applyPreferredDevice(id);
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

void KdeAudioOutputManager::useSystemDefaultDevice() {
  applyPreferredDevice(QByteArray());
}

void KdeAudioOutputManager::applyPreferredDevice(const QByteArray &id) {
  if (!m_playerService) return;

  m_playerService->setPreferredAudioOutput(id);

  QSettings settings;
  settings.setValue(QString::fromLatin1(kAudioOutputDeviceKey),
                    Playback::encodeAudioOutputId(id));
  settings.sync();
}

bool KdeAudioOutputManager::hasDevice(const QByteArray &id) const {
  if (id.isEmpty()) return false;

  for (const QAudioDevice &device : availableDevices()) {
    if (device.id() == id) return true;
  }

  return false;
}

void KdeAudioOutputManager::onAudioOutputsChanged() {
  const QByteArray activeId = currentDeviceId();

  if (!activeId.isEmpty() && !hasDevice(activeId) && !m_deviceLostNotified) {
    m_deviceLostNotified = true;

    if (m_playbackController &&
        m_playbackController->state() == PlaybackController::Playing) {
      m_playbackController->pause();
    }

    emit headphonesDisconnected();
  } else if (hasDevice(activeId)) {
    m_deviceLostNotified = false;
  }

  emit audioOutputsUpdated();
}

void KdeAudioOutputManager::onPlayerAudioOutputsChanged() {
  if (hasDevice(currentDeviceId())) m_deviceLostNotified = false;

  emit audioOutputsUpdated();
}

void KdeAudioOutputManager::onPlayerAudioDeviceChanged() {
  m_deviceLostNotified = false;
  emit currentDeviceChanged();
}
