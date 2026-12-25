#include "UiSettings.h"

#include "AppConfig.h"


UiSettings::UiSettings(QObject *parent) : QObject(parent) {
  m_showSearch = AppConfig::read<bool>(QStringLiteral("ui/showSearch"), true);
  m_showWave = AppConfig::read<bool>(QStringLiteral("ui/showWave"), true);
  m_showReleases = AppConfig::read<bool>(QStringLiteral("ui/showReleases"), true);
  m_showGenres = AppConfig::read<bool>(QStringLiteral("ui/showGenres"), true);
  m_showStations = AppConfig::read<bool>(QStringLiteral("ui/showStations"), true);
  m_showPodcasts = AppConfig::read<bool>(QStringLiteral("ui/showPodcasts"), true);
  m_showPlaylists = AppConfig::read<bool>(QStringLiteral("ui/showPlaylists"), true);
  m_showSport = AppConfig::read<bool>(QStringLiteral("ui/showSport"), true);
  m_showLiked = AppConfig::read<bool>(QStringLiteral("ui/showLiked"), true);
  m_showStats = AppConfig::read<bool>(QStringLiteral("ui/showStats"), true);
  m_sidebarCompact = AppConfig::read<bool>(QStringLiteral("ui/sidebarCompact"), false);
  m_showMenuBar = AppConfig::read<bool>(QStringLiteral("ui/showMenuBar"), false);
  m_closeToTray = AppConfig::read<bool>(QStringLiteral("ui/closeToTray"), true);
  m_trayShowCover = AppConfig::read<bool>(QStringLiteral("ui/trayShowCover"), true);
  m_ambientGlow = AppConfig::read<bool>(QStringLiteral("ui/ambientGlow"), true);
  m_layoutMode =
      AppConfig::read<QString>(QStringLiteral("ui/layoutMode"), QStringLiteral("auto"));
}

void UiSettings::setShowSearch(bool value) {
  if (m_showSearch == value) return;
  m_showSearch = value;
  AppConfig::write(QStringLiteral("ui/showSearch"), value);
  emit showSearchChanged();
}

void UiSettings::setShowWave(bool value) {
  if (m_showWave == value) return;
  m_showWave = value;
  AppConfig::write(QStringLiteral("ui/showWave"), value);
  emit showWaveChanged();
}

void UiSettings::setShowReleases(bool value) {
  if (m_showReleases == value) return;
  m_showReleases = value;
  AppConfig::write(QStringLiteral("ui/showReleases"), value);
  emit showReleasesChanged();
}

void UiSettings::setShowGenres(bool value) {
  if (m_showGenres == value) return;
  m_showGenres = value;
  AppConfig::write(QStringLiteral("ui/showGenres"), value);
  emit showGenresChanged();
}

void UiSettings::setShowStations(bool value) {
  if (m_showStations == value) return;
  m_showStations = value;
  AppConfig::write(QStringLiteral("ui/showStations"), value);
  emit showStationsChanged();
}

void UiSettings::setShowPodcasts(bool value) {
  if (m_showPodcasts == value) return;
  m_showPodcasts = value;
  AppConfig::write(QStringLiteral("ui/showPodcasts"), value);
  emit showPodcastsChanged();
}

void UiSettings::setShowPlaylists(bool value) {
  if (m_showPlaylists == value) return;
  m_showPlaylists = value;
  AppConfig::write(QStringLiteral("ui/showPlaylists"), value);
  emit showPlaylistsChanged();
}

void UiSettings::setShowSport(bool value) {
  if (m_showSport == value) return;
  m_showSport = value;
  AppConfig::write(QStringLiteral("ui/showSport"), value);
  emit showSportChanged();
}

void UiSettings::setShowLiked(bool value) {
  if (m_showLiked == value) return;
  m_showLiked = value;
  AppConfig::write(QStringLiteral("ui/showLiked"), value);
  emit showLikedChanged();
}

void UiSettings::setShowStats(bool value) {
  if (m_showStats == value) return;
  m_showStats = value;
  AppConfig::write(QStringLiteral("ui/showStats"), value);
  emit showStatsChanged();
}

void UiSettings::setSidebarCompact(bool value) {
  if (m_sidebarCompact == value) return;
  m_sidebarCompact = value;
  AppConfig::write(QStringLiteral("ui/sidebarCompact"), value);
  emit sidebarCompactChanged();
}

void UiSettings::setShowMenuBar(bool value) {
  if (m_showMenuBar == value) return;
  m_showMenuBar = value;
  AppConfig::write(QStringLiteral("ui/showMenuBar"), value);
  emit showMenuBarChanged();
}

void UiSettings::setCloseToTray(bool value) {
  if (m_closeToTray == value) return;
  m_closeToTray = value;
  AppConfig::write(QStringLiteral("ui/closeToTray"), value);
  emit closeToTrayChanged();
}

void UiSettings::setTrayShowCover(bool value) {
  if (m_trayShowCover == value) return;
  m_trayShowCover = value;
  AppConfig::write(QStringLiteral("ui/trayShowCover"), value);
  emit trayShowCoverChanged();
}

void UiSettings::setAmbientGlow(bool value) {
  if (m_ambientGlow == value) return;
  m_ambientGlow = value;
  AppConfig::write(QStringLiteral("ui/ambientGlow"), value);
  emit ambientGlowChanged();
}

void UiSettings::setLayoutMode(const QString &value) {
  const QString normalized = value.trimmed();
  if (m_layoutMode == normalized || normalized.isEmpty()) return;
  m_layoutMode = normalized;
  AppConfig::write(QStringLiteral("ui/layoutMode"), normalized);
  emit layoutModeChanged();
}
