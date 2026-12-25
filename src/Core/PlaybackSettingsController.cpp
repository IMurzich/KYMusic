#include "PlaybackSettingsController.h"
#include "../Player/PlayerService.h"
#include "StationStateStore.h"
#include "AppConfig.h"

namespace {

constexpr auto kCrossfadeKey = "playback/crossfadeSeconds";

} // namespace

PlaybackSettingsController::PlaybackSettingsController(PlayerService *playerService, QObject *parent)
    : QObject(parent), m_playerService(playerService) {
  Q_ASSERT(m_playerService != nullptr);

  m_crossfadeSeconds = qBound(
      0, AppConfig::read<int>(QString::fromLatin1(kCrossfadeKey), m_crossfadeSeconds),
      kMaxCrossfadeSeconds);
  KConfigGroup stationsGroup = AppConfig::group(QStringLiteral("stations"));
  m_saveStationEnabled = StationStateStore::isSaveEnabled(stationsGroup);

  m_playerService->setCrossfadeMs(m_crossfadeSeconds * 1000);
}

int PlaybackSettingsController::crossfadeSeconds() const {
  return m_crossfadeSeconds;
}

void PlaybackSettingsController::setCrossfadeSeconds(int seconds) {
  const int bounded = qBound(0, seconds, kMaxCrossfadeSeconds);

  if (m_crossfadeSeconds == bounded) return;

  m_crossfadeSeconds = bounded;
  m_playerService->setCrossfadeMs(bounded * 1000);

  AppConfig::write(QString::fromLatin1(kCrossfadeKey), bounded);

  emit crossfadeSecondsChanged();
}

bool PlaybackSettingsController::saveStationEnabled() const {
  return m_saveStationEnabled;
}

void PlaybackSettingsController::setSaveStationEnabled(bool enabled) {
  if (m_saveStationEnabled == enabled) return;

  m_saveStationEnabled = enabled;

  KConfigGroup stationsGroup = AppConfig::group(QStringLiteral("stations"));
  StationStateStore::setSaveEnabled(stationsGroup, enabled);

  emit saveStationEnabledChanged(enabled);
}
