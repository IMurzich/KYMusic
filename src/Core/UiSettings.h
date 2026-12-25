#pragma once

#include <QObject>
#include <QString>

// Настройки интерфейса из QML (группа [ui] в kymusicrc).
//
// QML-блоки QtCore.Settings не используются: они пишут файл через QSettings
// и портят формат KConfig. Единственный писатель — KSharedConfig через
// AppConfig, а QML работает с этими Q_PROPERTY.
class UiSettings : public QObject {
  Q_OBJECT

  Q_PROPERTY(bool showSearch READ showSearch WRITE setShowSearch NOTIFY showSearchChanged)
  Q_PROPERTY(bool showWave READ showWave WRITE setShowWave NOTIFY showWaveChanged)
  Q_PROPERTY(bool showReleases READ showReleases WRITE setShowReleases NOTIFY showReleasesChanged)
  Q_PROPERTY(bool showGenres READ showGenres WRITE setShowGenres NOTIFY showGenresChanged)
  Q_PROPERTY(bool showStations READ showStations WRITE setShowStations NOTIFY showStationsChanged)
  Q_PROPERTY(bool showPodcasts READ showPodcasts WRITE setShowPodcasts NOTIFY showPodcastsChanged)
  Q_PROPERTY(bool showPlaylists READ showPlaylists WRITE setShowPlaylists NOTIFY showPlaylistsChanged)
  Q_PROPERTY(bool showSport READ showSport WRITE setShowSport NOTIFY showSportChanged)
  Q_PROPERTY(bool showLiked READ showLiked WRITE setShowLiked NOTIFY showLikedChanged)
  Q_PROPERTY(bool showStats READ showStats WRITE setShowStats NOTIFY showStatsChanged)
  Q_PROPERTY(bool sidebarCompact READ sidebarCompact WRITE setSidebarCompact NOTIFY
                 sidebarCompactChanged)
  Q_PROPERTY(bool showMenuBar READ showMenuBar WRITE setShowMenuBar NOTIFY showMenuBarChanged)
  Q_PROPERTY(bool closeToTray READ closeToTray WRITE setCloseToTray NOTIFY closeToTrayChanged)
  Q_PROPERTY(bool trayShowCover READ trayShowCover WRITE setTrayShowCover NOTIFY trayShowCoverChanged)
  Q_PROPERTY(bool ambientGlow READ ambientGlow WRITE setAmbientGlow NOTIFY ambientGlowChanged)
  Q_PROPERTY(QString layoutMode READ layoutMode WRITE setLayoutMode NOTIFY layoutModeChanged)

public:
  explicit UiSettings(QObject *parent = nullptr);

  bool showSearch() const { return m_showSearch; }
  bool showWave() const { return m_showWave; }
  bool showReleases() const { return m_showReleases; }
  bool showGenres() const { return m_showGenres; }
  bool showStations() const { return m_showStations; }
  bool showPodcasts() const { return m_showPodcasts; }
  bool showPlaylists() const { return m_showPlaylists; }
  bool showSport() const { return m_showSport; }
  bool showLiked() const { return m_showLiked; }
  bool showStats() const { return m_showStats; }
  bool sidebarCompact() const { return m_sidebarCompact; }
  bool showMenuBar() const { return m_showMenuBar; }
  bool closeToTray() const { return m_closeToTray; }
  bool trayShowCover() const { return m_trayShowCover; }
  bool ambientGlow() const { return m_ambientGlow; }
  QString layoutMode() const { return m_layoutMode; }

  void setShowSearch(bool value);
  void setShowWave(bool value);
  void setShowReleases(bool value);
  void setShowGenres(bool value);
  void setShowStations(bool value);
  void setShowPodcasts(bool value);
  void setShowPlaylists(bool value);
  void setShowSport(bool value);
  void setShowLiked(bool value);
  void setShowStats(bool value);
  void setSidebarCompact(bool value);
  void setShowMenuBar(bool value);
  void setCloseToTray(bool value);
  void setTrayShowCover(bool value);
  void setAmbientGlow(bool value);
  void setLayoutMode(const QString &value);

signals:
  void showSearchChanged();
  void showWaveChanged();
  void showReleasesChanged();
  void showGenresChanged();
  void showStationsChanged();
  void showPodcastsChanged();
  void showPlaylistsChanged();
  void showSportChanged();
  void showLikedChanged();
  void showStatsChanged();
  void sidebarCompactChanged();
  void showMenuBarChanged();
  void closeToTrayChanged();
  void trayShowCoverChanged();
  void ambientGlowChanged();
  void layoutModeChanged();

private:
  bool m_showSearch = true;
  bool m_showWave = true;
  bool m_showReleases = true;
  bool m_showGenres = true;
  bool m_showStations = true;
  bool m_showPodcasts = true;
  bool m_showPlaylists = true;
  bool m_showSport = true;
  bool m_showLiked = true;
  bool m_showStats = true;
  bool m_sidebarCompact = false;
  bool m_showMenuBar = false;
  bool m_closeToTray = true;
  bool m_trayShowCover = true;
  bool m_ambientGlow = true;
  QString m_layoutMode = QStringLiteral("auto");
};
