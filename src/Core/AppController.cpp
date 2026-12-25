#include "AppController.h"
#include <QStringList>
#include "../Models/PersonalPlaylist.h"
#include "../Player/PlayerService.h"
#include "../Player/TrackCache.h"
#include "../Queue/QueueService.h"
#include "../Yandex/Account/AccountService.h"
#include "../Yandex/Auth/YandexAuth.h"
#include "../Yandex/Catalog/AlbumService.h"
#include "../Yandex/Catalog/AiService.h"
#include "../Yandex/Catalog/ArtistService.h"
#include "../Yandex/Catalog/CensorService.h"
#include "../Yandex/Catalog/GenreService.h"
#include "../Yandex/Catalog/SearchService.h"
#include "../Yandex/Catalog/StationService.h"
#include "../Yandex/Catalog/TrackListModelBase.h"
#include "../Yandex/Catalog/TrackService.h"
#include "../Download/DownloadService.h"
#include "../Yandex/Personal/LikesService.h"
#include "../Yandex/Personal/NewPlaylistsService.h"
#include "../Yandex/Personal/PersonalLanding.h"
#include "../Yandex/Personal/PlaylistService.h"
#include "../Yandex/Personal/RecentListeningService.h"
#include "../Yandex/Personal/YandexPersonal.h"
#include "../Ynison/YnisonClient.h"
#include "../Ynison/YnisonReporter.h"
#include "AppConfig.h"
#include "AudiobookPodcastService.h"
#include "KdeAudioOutputManager.h"
#include "LocalMusicService.h"
#include "MiniPlayerSettings.h"
#include "UiSettings.h"
#include "OfflineCacheService.h"
#include "PlayerAccentService.h"
#include "SleepTimerService.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QFile>
#include <QGuiApplication>

#if !defined(Q_OS_ANDROID)
#include <KAboutApplicationDialog>
#include <KAboutData>
#include <KHelpMenu>
#endif

AppController::AppController(YandexAuth *auth, AccountService *accountService, QObject *parent)
    : QObject(parent), m_auth(auth), m_accountService(accountService),
      m_searchService(new SearchService(m_auth, this)),
      m_trackService(new TrackService(m_auth, this)),
      m_yandexPersonal(new YandexPersonal(m_auth, this)),
      m_personalLanding(new PersonalLanding(m_auth, this)),
      m_recentListeningService(new RecentListeningService(m_auth, this)),
      m_playlistService(new PlaylistService(m_auth, this)),
      m_newPlaylistsService(new NewPlaylistsService(m_auth, m_playlistService, this)),
      m_likesService(new LikesService(m_auth, this)),
      m_albumService(new AlbumService(m_auth, this)),
      m_artistRadioAlbumService(new AlbumService(m_auth, this)),
      m_artistService(new ArtistService(m_auth, this)),
      m_genreService(new GenreService(m_auth, this)),
      m_stationService(new StationService(m_auth, this)), m_playerService(new PlayerService(this)),
      m_queueService(new QueueService(this)), m_playerAccentService(new PlayerAccentService(this)),
      m_audioQualityController(new AudioQualityController(this)),
      m_censorService(new CensorService(this)),
      m_aiService(new AiService(this)),
      m_playbackController(
          new PlaybackController(m_trackService, m_playerService, m_queueService,
                                 m_audioQualityController, m_censorService, this)),
      m_libraryController(new LibraryController(m_playlistService, m_artistService, m_likesService,
                                                m_playbackController, this)),
      m_personalController(new PersonalController(m_yandexPersonal, m_personalLanding,
                                                  m_newPlaylistsService, m_recentListeningService,
                                                  m_playbackController, m_playerService, this)),
      m_searchController(new SearchController(m_searchService, m_playbackController, this)),
      m_similarTracksModel(new SimilarTracksModel(this)),
      m_albumController(new AlbumController(m_albumService, m_artistService, m_playbackController,
                                            m_likesService, this)),
      m_artistController(new ArtistController(m_artistService, m_artistRadioAlbumService,
                                              m_playbackController, this)),
      m_genreController(new GenreController(m_genreService, m_playlistService, m_stationService,
                                            m_playbackController, this)),
      m_stationsController(new StationsController(m_stationService, m_playbackController,
                                                  m_playerService, this)),
      m_lyricsController(
          new LyricsController(m_trackService, m_playbackController, m_playerService, this)),
      m_themeController(new ThemeController(this)),
      m_accentController(new AccentController(m_playerAccentService, m_playbackController, this)),
      m_downloadService(new DownloadService(m_trackService, this)),
      m_updateController(new UpdateController(this)),
      m_crashReporter(new CrashReporter(this)),
      m_preloadController(new PreloadController(m_playbackController->trackCache(),
                                                m_playbackController->preloader(), this)),
      m_playbackSettingsController(new PlaybackSettingsController(m_playerService, this)),
      m_ynisonClient(new YnisonClient(this)),
      m_ynisonReporter(new YnisonReporter(m_ynisonClient, m_playerService, m_queueService, this)) {
  Q_ASSERT(m_auth != nullptr);
  Q_ASSERT(m_accountService != nullptr);

  m_uiSettings = new UiSettings(this);
  m_miniPlayerSettings = new MiniPlayerSettings(this);

  // Скрытие AI-треков: настройка хранится между запусками, а общий
  // фильтр моделей пересобирает все списки сразу.
  m_hideAiTracks = AppConfig::read<bool>(QStringLiteral("content/hideAiTracks"), false);
  m_autoDislikeAiTracks = AppConfig::read<bool>(QStringLiteral("content/autoDislikeAi"), false);
  m_skipAiTracks = AppConfig::read<bool>(QStringLiteral("content/skipAi"), false);

  // Громкость сохраняется между запусками в том же kymusicrc, что и
  // остальные настройки приложения.
  const double savedVolume = AppConfig::read<double>(QStringLiteral("audio/volume"), 1.0);
  m_userVolume = qBound(0.0f, static_cast<float>(savedVolume), 1.0f);
  m_playerService->setVolume(m_userVolume);

  // Последнюю станцию/волну и сессию «Моей волны» восстановим после
  // получения accountUid: состояние привязано к аккаунту и до
  // авторизации не применяется.
  KConfigGroup stationsGroup = AppConfig::group(QStringLiteral("stations"));
  KConfigGroup myWaveGroup = AppConfig::group(QStringLiteral("mywave"));
  m_saveStationEnabled = StationStateStore::isSaveEnabled(stationsGroup);
  if (m_saveStationEnabled) {
    m_pendingStationState = StationStateStore::load(stationsGroup);
    m_pendingMyWaveSession = MyWaveSessionStore::load(myWaveGroup);
  } else {
    StationStateStore::clear(stationsGroup);
    MyWaveSessionStore::clear(myWaveGroup);
    m_pendingStationState = SavedStationState{};
    m_pendingMyWaveSession = SavedMyWaveSession{};
  }

  TrackListModelBase::setTrackFilter([this](const Track &track) {
    if (!m_hideAiTracks) {
      return true;
    }

    return !isAiTrack(track);
  });

  m_statsController = new StatsController(this);

  m_sleepTimerService = new SleepTimerService(m_playbackController, m_playerService, this);
  m_audioOutputManager = new KdeAudioOutputManager(m_playbackController, m_playerService, this);
  m_offlineCacheService = new OfflineCacheService(m_trackService, this);
  m_playbackController->setOfflineCacheService(m_offlineCacheService);
  m_audiobookPodcastService = new AudiobookPodcastService(m_playbackController, m_playerService, this);
  m_localMusicService = new LocalMusicService(m_playbackController, this);

  connect(m_playerService, &PlayerService::playbackRateChanged, this,
          &AppController::playbackRateChanged);

  connectAccount();
  connectSearch();
  connectLibrary();
  connectAlbum();
  connectPersonal();
  connectArtist();
  connectGenre();
  connectStations();
  connectPlayback();
  connectPlayer();
  connectStationState();

  // Тихая проверка обновлений: результат только подсвечивается в окне,
  // ничего не открывая само.
  m_updateController->checkOnStartup();

  connect(m_queueService, &QueueService::queueChanged, this, [this]() {
    emit queueChanged();
    emit playbackSourceChanged();
  });

  connect(m_queueService, &QueueService::currentChanged, this,
          &AppController::queueChanged);

  // Ревизии бейджей: QML пересчитывает привязки после загрузки списков.
  connect(m_aiService, &AiService::listChanged, this, [this]() {
    ++m_aiRevision;
    // Список ИИ-артистов пришёл — пересобираем отфильтрованные списки.
    TrackListModelBase::refreshTrackFilters();
    emit aiChanged();
  });

  // База ИИ-артистов: поднимаем дисковый кэш и обновляем из сети при запуске.
  m_aiService->refresh();
  connect(m_censorService, &CensorService::listChanged, this, [this]() {
    ++m_censorRevision;
    emit censorChanged();
  });

  connect(
      m_downloadService,
      &DownloadService::statusChanged,
      this,
      &AppController::statusChanged);

  // Статус отчётов уходит в общую строку состояния: у контроллера он без
  // текста, поэтому строку берём у него самого.
  connect(m_crashReporter, &CrashReporter::statusChanged, this,
          [this]() { emit statusChanged(m_crashReporter->status()); });

  connect(m_likesService, &LikesService::likeChanged, this,
          [this](const QString &trackId, bool) {
            if (trackId == currentTrackId()) {
              emit currentTrackChanged();
            }
          });

  connect(m_likesService, &LikesService::albumLikeChanged, this,
          [this](const QString &, bool) {
            emit currentAlbumChanged();
          });

  connect(m_likesService, &LikesService::artistLikeChanged, this,
          [this](const QString &, bool) {
            emit currentArtistChanged();
          });

  connect(m_trackService, &TrackService::similarTracksReceived, this,
          [this](const QList<Track> &tracks) {
            m_similarTracksModel->setSimilarTracks(tracks);
          });

  // TODO(#482): вынести uid-провайдер в PlaybackController
  m_accountService->loadAccount();
}

AppController::~AppController() {
  saveStationStateNow();
  saveMyWaveSessionNow();

  // Уровень громкости сохраняется только при штатном закрытии
  // приложения и только пользовательский, без затухания таймера сна.
  AppConfig::write(QStringLiteral("audio/volume"), static_cast<double>(m_userVolume));
}

void AppController::connectAccount() {
  connect(m_accountService, &AccountService::accountReceived, this,
          [this](const Account &account) {
            const QString newAccountUid = QString::number(account.uid);
            if (!m_accountUid.isEmpty() && m_accountUid != newAccountUid) {
              clearStationState();
              clearSavedMyWaveSession();
              m_stationSavingBlocked = true;
              m_myWaveSavingBlocked = true;
              if (m_personalController) m_personalController->resetMyWaveSession();
              if (m_stationsController) m_stationsController->resetActiveStation();
              if (m_playbackController) m_playbackController->stop();
              if (m_queueService) {
                m_queueService->clear();
                m_queueService->clearSource();
              }
            }
            m_accountUid = newAccountUid;
            m_myWaveSavingBlocked = false;

            const QString displayName = account.displayName.trimmed();
            const QString firstName = account.firstName.trimmed();
            const QString name = !displayName.isEmpty()
                                     ? displayName
                                     : (!firstName.isEmpty() ? firstName
                                                             : account.login.trimmed());

            if (m_accountName != name) {
              m_accountName = name;
              emit accountChanged();
            }

            m_recentListeningService->setUserId(m_accountUid);
            m_recentListeningService->load(50, 10);
            m_libraryController->setUserId(m_accountUid);

            // Списки дизлайков и лайков грузим сразу при входе: они нужны не
            // страницей, а состоянием кнопок на треках.
            m_likesService->loadDislikedTracks(m_accountUid);
            m_likesService->loadLikedTracks(m_accountUid);

            m_playbackController->setUidProvider(
                [this]() -> QString {
                  return m_accountUid;
                });

            // Подключаемся к Ynison: только активное устройство-плеер
            // в долгоживущей WebSocket-сессии заставляет сервер писать
            // в «Историю прослушивания».
            if (m_auth->isAuthenticated() && m_ynisonClient) {
              m_ynisonClient->setToken(m_auth->token());
              m_ynisonClient->connectToYnison();

              if (m_ynisonReporter)
                m_ynisonReporter->start();
            }

            // Список личных плейлистов нужен в пикере «Добавить в плейлист»
            // на всех страницах — грузим сразу при входе, а не только
            // при открытии Медиатеки.
            m_libraryController->loadUserPlaylists(m_accountUid);

            // Сначала пытаемся восстановить сохранённую сессию «Моей волны»
            // без запроса к ротору; если её нет — загрузим один раз.
            tryRestoreMyWaveSession();
            m_personalController->ensureMyWaveLoaded();

            m_personalController->loadRecommendations();

            emit statusChanged(
                QStringLiteral("Выполнен вход: %1 (uid: %2)")
                    .arg(account.displayName)
                    .arg(account.uid));

            tryRestoreStationState();
          });

  connect(m_accountService, &AccountService::errorOccurred, this,
          &AppController::statusChanged);

  connect(m_auth, &YandexAuth::authenticationChanged, this, [this]() {
    if (!m_auth->isAuthenticated()) {
      clearStationState();
      clearSavedMyWaveSession();
      m_stationSavingBlocked = true;
      m_myWaveSavingBlocked = true;
      if (m_personalController) {
        m_personalController->resetMyWaveSession();
      }
      if (m_stationsController) {
        m_stationsController->resetActiveStation();
      }
      if (m_playbackController) {
        m_playbackController->stop();
      }
      if (m_queueService) {
        m_queueService->clear();
        m_queueService->clearSource();
      }
      if (m_ynisonReporter) {
        m_ynisonReporter->stop();
      }
      if (m_ynisonClient) {
        m_ynisonClient->disconnectFromYnison();
      }
    }
  });
}

void AppController::connectSearch() {
  connect(m_searchController, &SearchController::statusChanged, this,
          &AppController::statusChanged);

  connect(m_searchController, &SearchController::searchingChanged, this,
          &AppController::searchingChanged);

  connect(m_searchController, &SearchController::artistClicked, this,
          [this](const QString &artistId) {
            loadArtist(artistId);
          });

  connect(m_searchController, &SearchController::albumClicked, this,
          [this](const QString &albumId) {
            loadAlbum(albumId);
          });

  connect(m_searchController, &SearchController::podcastClicked, this,
          [this](const QString &albumId) {
            loadAlbum(albumId);
          });

  connect(m_searchController, &SearchController::playlistClicked, this,
          [this](const QString &uid, int kind) {
            selectPersonalPlaylist(uid, kind);
          });
}

void AppController::connectLibrarySignals() {
  connect(m_libraryController,
          &LibraryController::loadingLibraryPlaylistsChanged,
          this,
          &AppController::loadingLibraryPlaylistsChanged);

  connect(m_libraryController,
          &LibraryController::loadingLikedTracksChanged,
          this,
          &AppController::loadingLikedTracksChanged);

  connect(m_libraryController,
          &LibraryController::loadingLikedAlbumsChanged,
          this,
          &AppController::loadingLikedAlbumsChanged);

  connect(m_libraryController,
          &LibraryController::loadingLikedArtistsChanged,
          this,
          &AppController::loadingLikedArtistsChanged);

  connect(m_libraryController,
          &LibraryController::loadingPlaylistChanged,
          this,
          &AppController::loadingPlaylistChanged);

  connect(m_libraryController,
          &LibraryController::loadingArtistChanged,
          this,
          &AppController::loadingArtistChanged);
}

void AppController::connectLibrary() {
  connect(m_libraryController, &LibraryController::statusChanged, this,
          &AppController::statusChanged);

  connectLibrarySignals();

  // Дизлайки живут только в LikesService, поэтому об изменении состояния
  // сообщаем QML счётчиком, по которому пересчитываются привязки.
  connect(m_likesService, &LikesService::dislikeChanged, this, [this](const QString &, bool) {
    ++m_dislikesRevision;
    emit dislikesChanged();
  });

  connect(m_likesService, &LikesService::dislikesLoaded, this, [this]() {
    ++m_dislikesRevision;
    emit dislikesChanged();
  });

  connect(m_libraryController, &LibraryController::currentPlaylistChanged, this,
          &AppController::currentPlaylistChanged);

  connect(m_libraryController, &LibraryController::similarPlaylistsChanged, this,
          &AppController::similarPlaylistsChanged);

  connect(m_libraryController, &LibraryController::currentArtistChanged, this,
          &AppController::currentArtistChanged);
}

void AppController::connectAlbum() {
  connect(m_albumController, &AlbumController::statusChanged, this,
          &AppController::statusChanged);

  connect(m_albumController, &AlbumController::loadingChanged, this,
          &AppController::loadingAlbumChanged);

  connect(m_albumController, &AlbumController::albumChanged, this, [this]() {
    emit currentAlbumChanged();

    if (!m_playAlbumAfterLoad) {
      return;
    }

    m_playAlbumAfterLoad = false;

    if (m_albumController->albumModel()->count() <= 0) {
      emit statusChanged("В альбоме нет треков");
      return;
    }

    m_albumController->playAlbum();
  });

  connect(m_albumController, &AlbumController::trackSelected, this, [this](const Track &) {
    if (m_personalController) {
      m_personalController->deactivateMyWave();
    }
  });
}

void AppController::connectPersonal() {
  connect(m_personalController, &PersonalController::statusChanged, this,
          &AppController::statusChanged);

  connect(m_personalController, &PersonalController::loadingMyWaveChanged, this,
          &AppController::loadingMyWaveChanged);

  connect(m_personalController, &PersonalController::loadingMoreMyWaveChanged, this,
          &AppController::loadingMoreMyWaveChanged);

  connect(m_personalController, &PersonalController::loadingRecommendationsChanged, this,
          &AppController::loadingRecommendationsChanged);

  connect(m_personalController, &PersonalController::myWaveSessionChanged, this,
          &AppController::scheduleMyWaveSessionSave);

  connect(m_personalController, &PersonalController::recommendationsLoaded, this,
          &AppController::recommendationsLoaded);

  connect(m_personalController, &PersonalController::podcastsChanged, this,
          &AppController::podcastsChanged);

  connect(m_personalController, &PersonalController::personalPlaylistSelected, this,
          [this](const PersonalPlaylist &playlist) {
            m_libraryController->loadPlaylist(playlist.uid, playlist.kind);

            // Для персональных подборок («Собираем для вас»)
            // сервер не отдаёт similar-entities, поэтому
            // подставляем остальные плейлисты из того же раздела.

            m_libraryController->setSimilarPlaylistsFallback(
                m_personalController->recommendationPlaylistsData(
                    playlist.uid,
                    playlist.kind));
          });
}

void AppController::connectArtist() {
  connect(m_artistController, &ArtistController::statusChanged, this,
          &AppController::statusChanged);

  connect(m_artistController, &ArtistController::artistChanged, this,
          &AppController::currentArtistChanged);

  connect(m_artistController, &ArtistController::similarArtistSelected, this,
          [this](const QString &artistId) {
            loadArtist(artistId);
          });

  connect(m_artistController, &ArtistController::trackSelected, this, [this](const Track &) {
    if (m_personalController) {
      m_personalController->deactivateMyWave();
    }
  });
}

void AppController::connectGenre() {
  connect(m_genreController, &GenreController::statusChanged, this,
          &AppController::statusChanged);
}

void AppController::connectStations() {
  connect(m_stationsController, &StationsController::statusChanged, this,
          &AppController::statusChanged);
}

void AppController::connectPlayback() {
  connect(m_playbackController, &PlaybackController::currentTrackChanged, this,
          [this]() {
            emit currentTrackChanged();

            // Восстановленная на паузе станция ещё не играет: не пишем
            // статистику, не запускаем автопропуск и не грузим похожие.
            if (m_stationRestoreInProgress || m_playbackController->hasPendingRestore()) {
              return;
            }

            // Автодизлайк/пропуск ИИ-треков (если включены в настройках).
            handleAiTrackPolicy();

            const Track track = m_playbackController->currentTrack();

            if (track.id.isEmpty()) {
              return;
            }

            m_trackService->loadSimilarTracks(track.id);

            QString artistName;
            QString artistId;

            if (!track.artists.isEmpty()) {
              artistName = track.artists.first().name;
              artistId = track.artists.first().id;
            }

            // Статистика прослушиваний: каждый начатый трек — одно
            // прослушивание с длительностью дорожки.
            if (m_statsController) {
              m_statsController->recordPlay(
                  track.id, track.title, artistName, artistId, track.coverUri,
                  track.durationMs);
            }

            const QString message =
                artistName.isEmpty()
                    ? QStringLiteral("Выбран трек: %1").arg(track.title)
                    : QStringLiteral("Выбран трек: %1 — %2")
                          .arg(track.title)
                          .arg(artistName);

            emit statusChanged(message);
          });

  connect(m_playbackController, &PlaybackController::stateChanged, this,
          &AppController::playbackStateChanged);

  connect(m_playbackController, &PlaybackController::repeatModeChanged, this,
          &AppController::repeatModeChanged);

  connect(m_playbackController, &PlaybackController::shuffleChanged, this,
          &AppController::shuffleChanged);

  connect(m_playbackController, &PlaybackController::streamQualityInfoChanged, this,
          &AppController::streamQualityInfoChanged);

  connect(m_playbackController, &PlaybackController::raiseRequested, this,
          &AppController::raiseRequested);

  connect(m_playbackController, &PlaybackController::nextRequested, this,
          &AppController::next);

  connect(m_playbackController, &PlaybackController::volumeRequested, this,
          [this](double volume) {
            setVolume(static_cast<float>(volume));
          });

  connect(m_playbackController, &PlaybackController::playbackError, this,
          &AppController::statusChanged);

  connect(m_playbackController, &PlaybackController::playlistExhausted, this,
          [this](const QString &sourceType, const QString &) {
            // Жёсткий гард: при RepeatOne никогда не запускать My Wave или радиопотоки
            if (m_playbackController->repeatMode() == QueueService::RepeatOne) {
              return;
            }

            /*
             * My Wave:
             *
             * PlaybackController самостоятельно проходит очередь.
             * Когда текущая очередь закончилась, он сообщает
             * playlistExhausted. Только здесь My Wave должна
             * запросить следующую партию.
             */ 
            if (sourceType == "myWave") {
              m_personalController->handleMyWavePlaybackFinished();
              return;
            }

            if (sourceType == "artistRadio") {
              m_artistController->handleArtistRadioExhausted();
              return;
            }

            if (sourceType == "station") {
              m_stationsController->handleStationPlaylistExhausted();
              return;
            }

            if (sourceType == "likes") {
              return;
            }

            if (sourceType == "playlist") {
              const QVariantList similar =
                  m_libraryController->similarPlaylists();

              for (const QVariant &item : similar) {
                const QVariantMap map = item.toMap();
                const QString uid = map.value("uid").toString();
                const int kind = map.value("kind").toInt();

                if (uid.isEmpty() || kind <= 0) {
                  continue;
                }

                selectPersonalPlaylist(uid, kind);
                emit statusChanged("Похожий плейлист");
                return;
              }

            } else if (sourceType == "artist") {
              const SimilarArtistsModel *similar =
                  m_artistController->similarArtistsModel();

              if (similar->count() <= 0) {
                return;
              }

              const Artist first =
                  similar->artistAt(0);

              if (first.id.isEmpty()) {
                return;
              }

              loadArtist(first.id);

              emit statusChanged(
                  QStringLiteral("Похожий исполнитель: %1")
                      .arg(first.name));

            } else if (sourceType == "album") {
              const QString artistId = m_albumController->currentArtistId();

              if (artistId.isEmpty()) {
                return;
              }

              const QString artistName = m_albumController->currentArtistName();
              const QStringList playedTrackIds = m_albumController->currentAlbumTrackIds();
              m_artistController->continueFromAlbumRadio(artistId, artistName, playedTrackIds);
              emit statusChanged("Продолжение по альбомам исполнителя");
            }
          });
}

void AppController::connectPlayer() {
  connect(m_playerService, &PlayerService::playingChanged, this, [this]() {
    emit playingChanged();

    if (m_playerService->isPlaying()) {
      emit statusChanged("Воспроизведение");
    }
  });

  connect(m_playerService, &PlayerService::positionChanged, this,
          [this](qint64) {
            emit positionChanged();

            m_playbackController
                ->systemMediaControls()
                ->setPosition(
                    m_playerService->position());
          });

  connect(m_playerService, &PlayerService::durationChanged, this,
          [this](qint64) {
            emit durationChanged();
          });

  connect(m_playerService, &PlayerService::volumeChanged, this,
          &AppController::volumeChanged);

  connect(m_playerService, &PlayerService::playbackPaused, this,
          [this]() {
            emit statusChanged("Пауза");
          });

  connect(m_playerService, &PlayerService::playbackStopped, this,
          [this]() {
            emit statusChanged("Остановлено");
          });

  connect(m_playerService, &PlayerService::errorOccurred, this,
          [this](const QString &message) {
            emit statusChanged(
                QStringLiteral("Ошибка воспроизведения: %1")
                    .arg(message));
          });
}

void AppController::connectStationState() {
  m_stationSaveTimer.setSingleShot(true);
  m_stationSaveTimer.setInterval(300);
  connect(&m_stationSaveTimer, &QTimer::timeout, this, &AppController::saveStationStateNow);

  m_myWaveSaveTimer.setSingleShot(true);
  m_myWaveSaveTimer.setInterval(300);
  connect(&m_myWaveSaveTimer, &QTimer::timeout, this, &AppController::saveMyWaveSessionNow);

  m_stationPositionTimer.setInterval(5000);
  connect(&m_stationPositionTimer, &QTimer::timeout, this, [this]() {
    if (m_playbackController->state() != PlaybackController::Playing) {
      return;
    }
    if (hasActiveStationForSave()) {
      saveStationPlaybackNow();
    }
    if (hasMyWaveSessionForSave()) {
      saveMyWavePlaybackNow();
    }
  });
  m_stationPositionTimer.start();

  connect(m_queueService, &QueueService::queueChanged, this, [this]() {
    if (!m_stationRestoreInProgress) scheduleStationStateSave();
    if (!m_myWaveRestoreInProgress) scheduleMyWaveSessionSave();
  });

  // Открытие вкладки «Моя волна» или другой страницы не должно стирать
  // сохранённую станцию: очищаем её только когда реально зазвучал
  // не-станционный источник. Другая станция просто перезапишет состояние.
  connect(m_playerService, &PlayerService::playbackStarted, this, [this]() {
    if (m_stationRestoreInProgress) return;
    const bool stationLoading =
        m_stationsController != nullptr && m_stationsController->stationLoading();
    const bool managedStationPlaying =
        m_stationsController != nullptr && m_stationsController->isStationActive();
    if (!managedStationPlaying && !stationLoading) {
      clearStationState();
      if (m_stationsController) {
        m_stationsController->resetActiveStation();
      }
    }
  });

  connect(m_queueService, &QueueService::currentChanged, this, [this]() {
    if (!m_stationRestoreInProgress) scheduleStationStateSave();
    if (!m_myWaveRestoreInProgress) scheduleMyWaveSessionSave();
  });

  connect(m_queueService, &QueueService::repeatModeChanged, this, [this]() {
    if (!m_stationRestoreInProgress) scheduleStationStateSave();
    if (!m_myWaveRestoreInProgress) scheduleMyWaveSessionSave();
  });

  connect(m_queueService, &QueueService::shuffleChanged, this, [this]() {
    if (!m_stationRestoreInProgress) scheduleStationStateSave();
    if (!m_myWaveRestoreInProgress) scheduleMyWaveSessionSave();
  });

  connect(m_playbackController, &PlaybackController::currentTrackChanged, this, [this]() {
    if (!m_stationRestoreInProgress) scheduleStationStateSave();
    if (!m_myWaveRestoreInProgress) scheduleMyWaveSessionSave();
  });

  connect(m_playbackController, &PlaybackController::stateChanged, this, [this]() {
    if (m_stationRestoreInProgress) return;

    scheduleStationStateSave();
    if (!m_myWaveRestoreInProgress) scheduleMyWaveSessionSave();
    if (m_playbackController->state() == PlaybackController::Paused) {
      saveStationPlaybackNow();
      saveMyWavePlaybackNow();
    }
  });

  connect(m_playerService, &PlayerService::playbackPaused, this, [this]() {
    if (!m_stationRestoreInProgress) saveStationPlaybackNow();
    if (!m_myWaveRestoreInProgress) saveMyWavePlaybackNow();
  });

  connect(m_stationsController, &StationsController::activeStationChanged, this, [this]() {
    if (!m_stationRestoreInProgress) scheduleStationStateSave();
  });

  connect(m_playbackController, &PlaybackController::positionChanged, this,
          &AppController::positionChanged);

  connect(m_playbackController, &PlaybackController::playbackRequested, this, [this]() {
    if (m_auth == nullptr || !m_auth->isAuthenticated()) return;
    if (m_stationSavingBlocked &&
        m_stationsController != nullptr && m_stationsController->isStationActive()) {
      m_stationSavingBlocked = false;
    }
    if (m_myWaveSavingBlocked && m_personalController != nullptr &&
        m_personalController->isMyWaveQueueActive()) {
      m_myWaveSavingBlocked = false;
    }
    cancelPendingStationRestore();
    cancelPendingMyWaveRestore();
  });

  connect(m_stationsController, &StationsController::explicitStationRequested, this, [this]() {
    m_stationSavingBlocked = false;
    cancelPendingStationRestore();
  });

  connect(m_stationsController, &StationsController::stationClosing, this, [this]() {
    m_stationSavingBlocked = true;
    clearStationState();
  });

  connect(m_playbackSettingsController, &PlaybackSettingsController::saveStationEnabledChanged,
          this, [this](bool enabled) {
            m_saveStationEnabled = enabled;
            if (!enabled) {
              clearStationState();
              clearSavedMyWaveSession();
            } else {
              scheduleStationStateSave();
              scheduleMyWaveSessionSave();
            }
          });

  connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this]() {
    saveStationStateNow();
    saveMyWaveSessionNow();
  });
}

bool AppController::hasActiveStationForSave() const {
  if (!m_saveStationEnabled) return false;
  if (m_stationSavingBlocked) return false;
  if (m_accountUid.isEmpty()) return false;
  if (m_auth == nullptr || !m_auth->isAuthenticated()) return false;
  if (m_stationsController == nullptr || !m_stationsController->isStationActive()) return false;
  if (m_queueService == nullptr || m_queueService->count() <= 0) return false;
  if (m_queueService->sourceType() != QLatin1String("station")) return false;
  if (m_queueService->currentIndex() < 0 ||
      m_queueService->currentIndex() >= m_queueService->count()) {
    return false;
  }

  return !m_queueService->currentTrack().id.isEmpty();
}

void AppController::scheduleStationStateSave() {
  if (m_stationRestoreInProgress) return;
  m_stationSaveTimer.start();
}

void AppController::saveStationStateNow() {
  if (m_stationRestoreInProgress || !hasActiveStationForSave()) return;

  const QueueService::State queueState = m_queueService->state();

  SavedStationState state;
  state.valid = true;
  state.accountUid = m_accountUid;
  state.trackWave = m_stationsController->isTrackWave();
  state.type = m_stationsController->activeStationType();
  state.tag = m_stationsController->activeStationTag();
  state.title = m_stationsController->activeStationTitle();
  state.seedTrackId = state.trackWave ? m_stationsController->trackWaveSeedId() : QString();
  state.queue = queueState.tracks;
  state.originalQueue = queueState.originalTracks;
  state.currentIndex = queueState.currentIndex;
  state.repeatMode = static_cast<int>(queueState.repeatMode);
  state.shuffleEnabled = queueState.shuffleEnabled;
  state.currentTrackId = queueState.tracks.value(queueState.currentIndex).id;
  state.positionMs = m_playbackController->playbackPositionMs();

  if (state.currentTrackId.isEmpty()) return;

  KConfigGroup stationsGroup = AppConfig::group(QStringLiteral("stations"));
  StationStateStore::save(stationsGroup, state);
  StationStateStore::savePlayback(stationsGroup, state.currentTrackId, state.positionMs);
}

void AppController::saveStationPlaybackNow() {
  if (m_stationRestoreInProgress || !hasActiveStationForSave()) return;

  const Track track = m_queueService->currentTrack();
  if (track.id.isEmpty()) return;

  KConfigGroup stationsGroup = AppConfig::group(QStringLiteral("stations"));
  StationStateStore::savePlayback(stationsGroup, track.id,
                                  m_playbackController->playbackPositionMs());
}

void AppController::clearStationState() {
  m_stationSaveTimer.stop();
  m_pendingStationState = SavedStationState{};

  KConfigGroup stationsGroup = AppConfig::group(QStringLiteral("stations"));
  StationStateStore::clear(stationsGroup);
}

void AppController::cancelPendingStationRestore() {
  if (m_stationRestoreAttempted) return;

  m_stationRestoreAttempted = true;
  clearStationState();
}

void AppController::tryRestoreStationState() {
  if (m_stationRestoreAttempted) return;
  if (m_accountUid.isEmpty() || m_auth == nullptr || !m_auth->isAuthenticated()) return;

  m_stationRestoreAttempted = true;

  if (!m_saveStationEnabled) {
    clearStationState();
    return;
  }

  if (!m_pendingStationState.valid) return;

  const SavedStationState state = m_pendingStationState;
  if (state.accountUid != m_accountUid) {
    clearStationState();
    return;
  }

  if (m_queueService->count() > 0 || !m_playbackController->currentTrack().id.isEmpty()) {
    m_pendingStationState = SavedStationState{};
    return;
  }

  m_pendingStationState = SavedStationState{};

  QueueService::State queueState;
  queueState.tracks = state.queue;
  queueState.originalTracks = state.originalQueue;
  queueState.currentIndex = state.currentIndex;
  queueState.repeatMode = static_cast<QueueService::RepeatMode>(state.repeatMode);
  queueState.shuffleEnabled = state.shuffleEnabled;

  m_stationRestoreInProgress = true;
  const bool restored =
      m_stationsController != nullptr &&
      m_stationsController->restoreStation(state.type, state.tag, state.title,
                                           state.trackWave, state.seedTrackId,
                                           queueState, state.positionMs);
  m_stationRestoreInProgress = false;

  if (!restored) {
    clearStationState();
    return;
  }

  scheduleStationStateSave();
}

bool AppController::hasMyWaveSessionForSave() const {
  if (!m_saveStationEnabled) return false;
  if (m_myWaveSavingBlocked) return false;
  if (m_myWaveRestoreInProgress) return false;
  if (m_accountUid.isEmpty()) return false;
  if (m_auth == nullptr || !m_auth->isAuthenticated()) return false;
  if (m_personalController == nullptr) return false;
  return m_personalController->myWaveModel()->hasSourceTracks();
}

void AppController::scheduleMyWaveSessionSave() {
  if (m_myWaveRestoreInProgress) return;
  m_myWaveSaveTimer.start();
}

void AppController::saveMyWaveSessionNow() {
  if (m_myWaveRestoreInProgress || !hasMyWaveSessionForSave()) return;

  SavedMyWaveSession state = m_personalController->myWaveSessionState();
  if (state.tracks.isEmpty()) return;

  state.valid = true;
  state.accountUid = m_accountUid;

  KConfigGroup myWaveGroup = AppConfig::group(QStringLiteral("mywave"));
  MyWaveSessionStore::save(myWaveGroup, state);
  if (state.queueActive && !state.currentTrackId.isEmpty()) {
    MyWaveSessionStore::savePlayback(myWaveGroup, state.currentTrackId, state.positionMs);
  }
}

void AppController::saveMyWavePlaybackNow() {
  if (m_myWaveRestoreInProgress || !hasMyWaveSessionForSave()) return;
  if (m_personalController == nullptr || !m_personalController->isMyWaveQueueActive()) return;
  if (m_queueService == nullptr || m_queueService->sourceType() != QLatin1String("myWave")) {
    return;
  }

  const Track track = m_queueService->currentTrack();
  if (track.id.isEmpty()) return;

  KConfigGroup myWaveGroup = AppConfig::group(QStringLiteral("mywave"));
  MyWaveSessionStore::savePlayback(myWaveGroup, track.id,
                                   m_playbackController->playbackPositionMs());
}

void AppController::clearSavedMyWaveSession() {
  m_myWaveSaveTimer.stop();
  m_pendingMyWaveSession = SavedMyWaveSession{};

  KConfigGroup myWaveGroup = AppConfig::group(QStringLiteral("mywave"));
  MyWaveSessionStore::clear(myWaveGroup);
}

void AppController::cancelPendingMyWaveRestore() {
  if (m_myWaveRestoreAttempted) return;

  m_myWaveRestoreAttempted = true;
  m_pendingMyWaveSession = SavedMyWaveSession{};
}

void AppController::tryRestoreMyWaveSession() {
  if (m_myWaveRestoreAttempted) return;
  if (m_accountUid.isEmpty() || m_auth == nullptr || !m_auth->isAuthenticated()) return;

  m_myWaveRestoreAttempted = true;

  if (!m_saveStationEnabled) {
    clearSavedMyWaveSession();
    return;
  }

  if (!m_pendingMyWaveSession.valid) return;

  SavedMyWaveSession state = m_pendingMyWaveSession;
  m_pendingMyWaveSession = SavedMyWaveSession{};

  if (state.accountUid != m_accountUid) {
    clearSavedMyWaveSession();
    return;
  }

  // Если к моменту восстановления очередь уже занята, список волны всё
  // равно возвращаем, но чужую очередь не перезаписываем.
  if (m_queueService->count() > 0 || !m_playbackController->currentTrack().id.isEmpty()) {
    state.queueActive = false;
    state.queue.clear();
    state.originalQueue.clear();
    state.currentIndex = -1;
    state.currentTrackId.clear();
    state.positionMs = 0;
  }

  m_myWaveRestoreInProgress = true;
  const bool restored =
      m_personalController != nullptr && m_personalController->restoreMyWaveSession(state);
  m_myWaveRestoreInProgress = false;

  if (!restored) {
    clearSavedMyWaveSession();
    return;
  }

  // Активная очередь волны главнее сохранённой станции: иначе после
  // перезапуска станция попыталась бы занять ту же очередь.
  if (state.queueActive) {
    clearStationState();
  }

  m_myWaveSavingBlocked = false;
  scheduleMyWaveSessionSave();
}

void AppController::toggleLike(const QString &trackId, bool liked) {
  if (m_accountUid.isEmpty()) {
    emit statusChanged("Пользователь не авторизован");
    return;
  }

  const QString id = trackId.trimmed();

  if (id.isEmpty()) {
    emit statusChanged("ID трека не указан");
    return;
  }

  const bool wasLiked = liked;

  if (wasLiked) {
    m_likesService->removeLike(m_accountUid, id);
  } else {
    m_likesService->addLike(m_accountUid, id);
  }

  // Фидбек ротора: станция запоминает, что трек понравился/не понравился.
  if (m_playbackController->queueService()->sourceType() == "station") {
    m_stationsController->reportStationLikeChanged(id, !wasLiked);
  }
}

void AppController::toggleDislike(const QString &trackId, bool disliked) {
  if (m_accountUid.isEmpty()) {
    emit statusChanged("Пользователь не авторизован");
    return;
  }

  const QString id = trackId.trimmed();

  if (id.isEmpty()) {
    emit statusChanged("ID трека не указан");
    return;
  }

  const bool wasDisliked = disliked;

  if (wasDisliked) {
    m_likesService->removeDislike(m_accountUid, id);
  } else {
    m_likesService->addDislike(m_accountUid, id);
  }

  // Фидбек ротора: станция и Моя волна запоминают дизлайк.
  if (m_playbackController->queueService()->sourceType() == "station") {
    m_stationsController->reportStationDislike(id, !wasDisliked);
  }

  m_personalController->reportMyWaveDislike(id, !wasDisliked);
}

bool AppController::isTrackDisliked(const QString &trackId) const {
  return m_likesService->isDisliked(trackId);
}

int AppController::dislikesRevision() const {
  return m_dislikesRevision;
}

bool AppController::isAiArtist(const QString &artistId) const {
  return m_aiService->isAiArtist(artistId);
}

bool AppController::hideAiTracks() const {
  return m_hideAiTracks;
}

void AppController::setHideAiTracks(bool enabled) {
  if (m_hideAiTracks == enabled) return;

  m_hideAiTracks = enabled;

  AppConfig::write(QStringLiteral("content/hideAiTracks"), enabled);

  TrackListModelBase::refreshTrackFilters();

  emit hideAiTracksChanged();
}

bool AppController::autoDislikeAiTracks() const {
  return m_autoDislikeAiTracks;
}

void AppController::setAutoDislikeAiTracks(bool enabled) {
  if (m_autoDislikeAiTracks == enabled) return;

  m_autoDislikeAiTracks = enabled;

  AppConfig::write(QStringLiteral("content/autoDislikeAi"), enabled);

  emit autoDislikeAiTracksChanged();
}

bool AppController::skipAiTracks() const {
  return m_skipAiTracks;
}

void AppController::setSkipAiTracks(bool enabled) {
  if (m_skipAiTracks == enabled) return;

  m_skipAiTracks = enabled;
  m_aiSkipStreak = 0;

  AppConfig::write(QStringLiteral("content/skipAi"), enabled);

  emit skipAiTracksChanged();
}

bool AppController::isAiTrack(const Track &track) const {
  for (const Artist &artist : track.artists) {
    if (!artist.id.trimmed().isEmpty() && m_aiService->isAiArtist(artist.id)) {
      return true;
    }
  }

  return false;
}

bool AppController::currentTrackIsAi() const {
  return isAiTrack(m_playbackController->currentTrack());
}

void AppController::handleAiTrackPolicy() {
  if (!m_autoDislikeAiTracks && !m_skipAiTracks) return;

  const Track track = m_playbackController->currentTrack();
  if (track.id.isEmpty()) return;

  if (!isAiTrack(track)) {
    m_aiSkipStreak = 0;
    return;
  }

  if (m_autoDislikeAiTracks && !m_accountUid.isEmpty() &&
      !m_likesService->isDisliked(track.id)) {
    toggleDislike(track.id, true);
  }

  // Пропускаем не больше 30 треков подряд: защита от зацикливания,
  // если вся очередь состоит из ИИ-треков.
  if (m_skipAiTracks && m_aiSkipStreak < 30) {
    ++m_aiSkipStreak;
    QMetaObject::invokeMethod(this, [this]() { next(); }, Qt::QueuedConnection);
  }
}

bool AppController::isTrackUncensored(const QString &trackId) const {
  return !m_censorService->replacementUrl(trackId).isEmpty();
}

int AppController::aiRevision() const {
  return m_aiRevision;
}

int AppController::censorRevision() const {
  return m_censorRevision;
}

void AppController::toggleAlbumLike() {
  const QString albumId = m_albumController->albumId();

  // почему-то accountReceived иногда приходит дважды — завёл баг
  if (m_accountUid.isEmpty() || albumId.isEmpty()) {
    return;
  }

  if (m_likesService->isAlbumLiked(albumId)) {
    m_likesService->removeAlbumLike(m_accountUid, albumId);
  } else {
    m_likesService->addAlbumLike(m_accountUid, albumId);
  }
}

void AppController::toggleArtistLike() {
  const QString artistId = m_artistController->artistId();

  if (m_accountUid.isEmpty() || artistId.isEmpty()) {
    return;
  }

  if (m_likesService->isArtistLiked(artistId)) {
    m_likesService->removeArtistLike(m_accountUid, artistId);
  } else {
    m_likesService->addArtistLike(m_accountUid, artistId);
  }
}

QString AppController::playbackSourceTitle() const {
  return m_queueService->sourceTitle();
}

QString AppController::playbackSourceType() const {
  return m_queueService->sourceType();
}

QString AppController::currentCodec() const {
  return m_playbackController->currentCodec();
}

int AppController::currentBitrate() const {
  return m_playbackController->currentBitrate();
}

int AppController::queueCount() const {
  return m_queueService->count();
}

int AppController::queueCurrentIndex() const {
  return m_queueService->currentIndex();
}

QVariantMap AppController::queueTrackData(int index) const {
  QVariantMap result;

  const Track track =
      m_queueService->trackAt(index);

  if (track.id.isEmpty()) {
    return result;
  }

  result.insert("id", track.id);
  result.insert("title", track.title);
  result.insert("coverUri", track.coverUri);
  result.insert(
      "durationMs",
      static_cast<qlonglong>(track.durationMs));

  if (!track.artists.isEmpty()) {
    result.insert(
        "artist",
        track.artists.first().name);

    result.insert(
        "artistId",
        track.artists.first().id);
  } else {
    result.insert("artist", "");
    result.insert("artistId", "");
  }

  return result;
}

void AppController::selectQueueTrack(int index) {
  if (m_playbackController != nullptr) {
    m_playbackController->playQueueTrack(index);
  }
}

SearchModel *AppController::searchModel() const {
  return m_searchController->model();
}

SearchArtistsModel *AppController::searchArtistsModel() const {
  return m_searchController->artistsModel();
}

SearchAlbumsModel *AppController::searchAlbumsModel() const {
  return m_searchController->albumsModel();
}

SearchPlaylistsModel *AppController::searchPlaylistsModel() const {
  return m_searchController->playlistsModel();
}

SearchController *AppController::searchController() const {
  return m_searchController;
}

SimilarTracksModel *AppController::similarTracksModel() const {
  return m_similarTracksModel;
}

MyWaveModel *AppController::myWaveModel() const {
  return m_personalController->myWaveModel();
}

PersonalPlaylistsModel *AppController::personalPlaylistsModel() const {
  return m_personalController->personalPlaylistsModel();
}

PlaylistModel *AppController::playlistModel() const {
  return m_libraryController->playlistModel();
}

RecentListeningModel *AppController::recentListeningModel() const {
  return m_personalController->recentListeningModel();
}

AlbumController *AppController::albumController() const {
   return m_albumController;
 }

ArtistController *AppController::artistController() const {
   return m_artistController;
 }

PersonalController *AppController::personalController() const {
   return m_personalController;
 }

GenreController *AppController::genreController() const {
return m_genreController;
}

StationsController *AppController::stationsController() const {
  return m_stationsController;
}

LyricsController *AppController::lyricsController() const {
  return m_lyricsController;
}

ThemeController *AppController::themeController() const {
  return m_themeController;
}

UpdateController *AppController::updateController() const {
  return m_updateController;
}

CrashReporter *AppController::crashReporter() const {
  return m_crashReporter;
}

PreloadController *AppController::preloadController() const {
  return m_preloadController;
}

PlaybackSettingsController *AppController::playbackSettingsController() const {
  return m_playbackSettingsController;
}

AccentController *AppController::accentController() const {
  return m_accentController;
}

AudioQualityController *AppController::audioQualityController() const {
  return m_audioQualityController;
}

StatsController *AppController::statsController() const {
  return m_statsController;
}

PlaybackController *AppController::playbackController() const {
  return m_playbackController;
}

PlayerService *AppController::playerService() const {
  return m_playerService;
}

OfflineCacheService *AppController::offlineCacheService() const {
  return m_offlineCacheService;
}

AudiobookPodcastService *AppController::audiobookPodcastService() const {
  return m_audiobookPodcastService;
}

LocalMusicService *AppController::localMusicService() const {
  return m_localMusicService;
}

void AppController::playLocalTrack(int index) {
  if (m_localMusicService) {
    m_localMusicService->playLocalTrack(index);
  }
}

SleepTimerService *AppController::sleepTimerService() const {
  return m_sleepTimerService;
}

KdeAudioOutputManager *AppController::audioOutputManager() const {
  return m_audioOutputManager;
}

UiSettings *AppController::uiSettings() const {
  return m_uiSettings;
}

MiniPlayerSettings *AppController::miniPlayerSettings() const {
  return m_miniPlayerSettings;
}

qreal AppController::playbackRate() const {
  return m_playerService ? m_playerService->playbackRate() : 1.0;
}

void AppController::setPlaybackRate(qreal rate) {
  if (m_playerService) {
    m_playerService->setPlaybackRate(rate);
  }
}

void AppController::playOfflineTrack(const QString &trackId) {
  if (!m_offlineCacheService) return;
  const QString path = m_offlineCacheService->cachedTrackPath(trackId);
  if (!path.isEmpty() && QFile::exists(path)) {
    Track t;
    t.id = trackId;
    m_playbackController->playTrack(t);
  }
}

bool AppController::isSearching() const {
  return m_searchController->isSearching();
}

bool AppController::isPlaying() const {
  return m_playerService->isPlaying();
}

bool AppController::isLoadingMyWave() const {
  return m_personalController->isLoadingMyWave();
}

bool AppController::isLoadingMoreMyWave() const {
  return m_personalController->isLoadingMoreMyWave();
}

bool AppController::isLoadingRecommendations() const {
  return m_personalController->isLoadingRecommendations();
}

bool AppController::isLoadingPlaylist() const {
  return m_libraryController->isLoadingPlaylist();
}

bool AppController::isLoadingAlbum() const {
  return m_albumController->isLoading();
}

bool AppController::isLoadingArtist() const {
  return m_artistController->isLoading();
}

QString AppController::currentPlaylistTitle() const {
  return m_libraryController->currentPlaylistTitle();
}

QString AppController::currentPlaylistCoverUri() const {
  return m_libraryController->currentPlaylistCoverUri();
}

int AppController::currentPlaylistTrackCount() const {
  return m_libraryController->currentPlaylistTrackCount();
}

int AppController::currentPlaylistKind() const {
  return m_libraryController->currentPlaylistKind();
}

QVariantList AppController::similarPlaylists() const {
  return m_libraryController->similarPlaylists();
}

QVariantList AppController::podcasts() const {
  return m_personalController->podcasts();
}

QString AppController::currentAlbumTitle() const {
  return m_albumController->albumTitle();
}

int AppController::currentAlbumTrackCount() const {
  return m_albumController->albumTrackCount();
}

QString AppController::currentAlbumCoverUri() const {
  return m_albumController->albumCoverUri();
}

bool AppController::currentAlbumLiked() const {
  const QString albumId =
      m_albumController->albumId();

  if (albumId.isEmpty()) {
    return false;
  }

  return m_likesService->isAlbumLiked(albumId);
}

QString AppController::currentArtistName() const {
  return m_artistController->artistName();
}

QString AppController::accountName() const {
  return m_accountName;
}

QString AppController::currentArtistCoverUri() const {
  return m_artistController->artistCoverUri();
}

QString AppController::currentArtistGenres() const {
  return m_artistController->artistGenres();
}

int AppController::currentArtistTrackCount() const {
  return m_artistController->artistModel()->count();
}

bool AppController::currentArtistLiked() const {
  const QString artistId =
      m_artistController->artistId();

  if (artistId.isEmpty()) {
    return false;
  }

  return m_likesService->isArtistLiked(artistId);
}

QString AppController::currentTrackId() const {
  return m_playbackController->currentTrack().id;
}

bool AppController::currentTrackLiked() const {
  const QString trackId =
      currentTrackId();

  if (trackId.isEmpty()) {
    return false;
  }

  return m_likesService->isLiked(trackId);
}

QString AppController::currentTrackTitle() const {
  return m_playbackController->currentTrack().title;
}

QString AppController::currentTrackArtist() const {
  const Track track =
      m_playbackController->currentTrack();

  return track.artists.isEmpty()
             ? QString()
             : track.artists.first().name;
}

QString AppController::currentTrackArtistId() const {
  const Track track =
      m_playbackController->currentTrack();

  return track.artists.isEmpty()
             ? QString()
             : track.artists.first().id;
}

QVariantList AppController::currentTrackArtists() const {
  return artistsToVariantList(m_playbackController->currentTrack().artists);
}

QString AppController::currentTrackAlbumTitle() const {
  const Track track =
      m_playbackController->currentTrack();

  return track.albums.isEmpty()
             ? QString()
             : track.albums.first().title;
}

QString AppController::currentTrackAlbumId() const {
  const Track track =
      m_playbackController->currentTrack();

  return track.albums.isEmpty()
             ? QString()
             : track.albums.first().id;
}

void AppController::copyTrack(const QString &title,
                              const QString &artist) {
  if (title.trimmed().isEmpty()) {
    return;
  }

  QString text;

  if (artist.trimmed().isEmpty()) {
    text = title.trimmed();
  } else {
    text = artist.trimmed() + " - " + title.trimmed();
  }

  QGuiApplication::clipboard()->setText(text);

  emit statusChanged(
      QStringLiteral("Скопировано: %1").arg(text));
}

QString AppController::currentTrackCoverUri() const {
  return m_playbackController->currentTrack().coverUri;
}

void AppController::downloadCurrentTrack() {
  const Track track =
      m_playbackController->currentTrack();

  if (track.id.isEmpty()) {
    emit statusChanged("Нет трека для скачивания");
    return;
  }

  m_downloadService->downloadCurrentTrack(track);
}

void AppController::addTrackNextInQueue(const QString &trackId, const QString &title,
                                        const QString &artist, const QString &album,
                                        const QString &coverUri, int durationMs) {
  const QString id = trackId.trimmed();
  if (id.isEmpty()) return;

  Track track;
  track.id = id;
  track.title = title;
  track.coverUri = coverUri;
  track.durationMs = durationMs;

  if (!artist.trimmed().isEmpty()) {
    Artist trackArtist;
    trackArtist.name = artist.trimmed();
    track.artists.append(trackArtist);
  }

  if (!album.trimmed().isEmpty()) {
    Album trackAlbum;
    trackAlbum.title = album.trimmed();
    track.albums.append(trackAlbum);
  }

  if (m_queueService) {
    m_queueService->insertTrackNext(track);
    emit statusChanged(tr("«%1» добавлен следующим в очередь").arg(title));
  }
}

void AppController::downloadTrack(const QString &trackId, const QString &title,
                                  const QString &artist, const QString &album,
                                  const QString &coverUri, int durationMs) {
  const QString id = trackId.trimmed();

  if (id.isEmpty()) {
    emit statusChanged("Нет трека для скачивания");
    return;
  }

  Track track;
  track.id = id;
  track.title = title;
  track.coverUri = coverUri;
  track.durationMs = durationMs;

  if (!artist.trimmed().isEmpty()) {
    Artist trackArtist;
    trackArtist.name = artist.trimmed();
    track.artists.append(trackArtist);
  }

  if (!album.trimmed().isEmpty()) {
    Album trackAlbum;
    trackAlbum.title = album.trimmed();
    track.albums.append(trackAlbum);
  }

  m_downloadService->downloadCurrentTrack(track);
}

bool AppController::isTrackCached(const QString &trackId) const {
  if (trackId.isEmpty() || !m_playbackController || !m_playbackController->trackCache()) {
    return false;
  }
  return m_playbackController->trackCache()->contains(TrackCache::identityFor(trackId));
}

void AppController::downloadPlaylistTracks() {
  if (!m_libraryController || !m_libraryController->playlistModel()) return;
  PlaylistModel *pm = m_libraryController->playlistModel();
  QList<Track> tracks;
  for (int i = 0; i < pm->count(); ++i) {
    const Track t = pm->trackAt(i);
    if (!t.id.isEmpty()) {
      tracks.append(t);
      const QString artistName = t.artists.isEmpty() ? QString() : t.artists.first().name;
      const QString albumTitle = t.albums.isEmpty() ? QString() : t.albums.first().title;
      downloadTrack(t.id, t.title, artistName, albumTitle, t.coverUri, t.durationMs);
    }
  }
  if (m_offlineCacheService && !tracks.isEmpty()) {
    const QString plTitle = currentPlaylistTitle();
    m_offlineCacheService->downloadPlaylist(plTitle, plTitle, currentPlaylistCoverUri(), tracks);
  }
}

void AppController::downloadLikedTracks() {
  if (!m_libraryController || !m_libraryController->likedTracksModel()) return;
  LikedTracksModel *lm = m_libraryController->likedTracksModel();
  for (int i = 0; i < lm->count(); ++i) {
    const Track t = lm->trackAt(i);
    if (!t.id.isEmpty()) {
      const QString artistName = t.artists.isEmpty() ? QString() : t.artists.first().name;
      const QString albumTitle = t.albums.isEmpty() ? QString() : t.albums.first().title;
      downloadTrack(t.id, t.title, artistName, albumTitle, t.coverUri, t.durationMs);
    }
  }
}

void AppController::downloadAlbumTracks() {
  if (!m_albumController || !m_albumController->albumModel()) return;
  AlbumModel *am = m_albumController->albumModel();
  QList<Track> tracks;
  for (int i = 0; i < am->count(); ++i) {
    const Track t = am->trackAt(i);
    if (!t.id.isEmpty()) {
      tracks.append(t);
      const QString artistName = t.artists.isEmpty() ? QString() : t.artists.first().name;
      const QString albumTitle = t.albums.isEmpty() ? QString() : t.albums.first().title;
      downloadTrack(t.id, t.title, artistName, albumTitle, t.coverUri, t.durationMs);
    }
  }
  if (m_offlineCacheService && !tracks.isEmpty()) {
    const QString albId = tracks.first().albums.isEmpty() ? QString() : tracks.first().albums.first().id;
    const QString albTitle = tracks.first().albums.isEmpty() ? QString() : tracks.first().albums.first().title;
    m_offlineCacheService->downloadAlbum(albId, albTitle, tracks.first().coverUri, tracks);
  }
}

void AppController::startPlaylistWave(const QString &uid, int kind, const QString &title) {
  if (m_stationsController) {
    const QString effectiveUid = uid.isEmpty() ? m_accountUid : uid;
    if (m_libraryController && m_libraryController->playlistModel() && m_libraryController->playlistModel()->count() > 0) {
      const Track firstTrack = m_libraryController->playlistModel()->trackAt(0);
      if (!firstTrack.id.isEmpty()) {
        const QString stationTitle = title.isEmpty() ? QStringLiteral("Моя волна по плейлисту") : title;
        m_stationsController->startTrackWave(firstTrack.id, stationTitle);
        return;
      }
    }
    const QString tag = QStringLiteral("%1_%2").arg(effectiveUid).arg(kind);
    m_stationsController->playStation(QStringLiteral("playlist"), tag, title.isEmpty() ? QStringLiteral("Моя волна по плейлисту") : title);
  }
}

void AppController::startCollectionWave() {
  ensureMyWaveLoaded();
}

DownloadService *AppController::downloadService() const {
  return m_downloadService;
}

qint64 AppController::position() const {
  return m_playbackController->playbackPositionMs();
}

qint64 AppController::duration() const {
  return m_playerService->duration();
}

PlaybackController::PlaybackState AppController::playbackState() const {
  return m_playbackController->state();
}

int AppController::repeatMode() const {
  return static_cast<int>(
      m_playbackController->repeatMode());
}

bool AppController::shuffleEnabled() const {
  return m_playbackController->shuffleEnabled();
}

float AppController::volume() const {
  return m_playerService->volume();
}

void AppController::setVolume(float volume) {
  m_playerService->setVolume(volume);
  m_userVolume = m_playerService->volume();
}

void AppController::loadGenres() {
  m_genreController->loadGenres();
}

void AppController::showAboutAppDialog() {
#if !defined(Q_OS_ANDROID)
  auto *dialog = new KAboutApplicationDialog(KAboutData::applicationData(), nullptr);
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->show();
  dialog->raise();
  dialog->activateWindow();
#endif
}

void AppController::showAboutKdeDialog() {
#if !defined(Q_OS_ANDROID)
  auto *helpMenu = new KHelpMenu(nullptr, KAboutData::applicationData());
  helpMenu->aboutKDE();
#endif
}

void AppController::openSettings() {
  emit settingsRequested();
}

void AppController::copyCurrentTrackTitle() {
  const QString title = currentTrackTitle();
  const QString artist = currentTrackArtist();
  if (!title.isEmpty()) {
    copyTrack(title, artist);
  }
}

void AppController::logout() {
  clearStationState();
  clearSavedMyWaveSession();
  m_stationSavingBlocked = true;
  m_myWaveSavingBlocked = true;
  if (m_personalController) {
    m_personalController->resetMyWaveSession();
  }
  if (m_stationsController) {
    m_stationsController->resetActiveStation();
  }
  if (m_playbackController) {
    m_playbackController->stop();
  }
  if (m_queueService) {
    m_queueService->clear();
    m_queueService->clearSource();
  }
  if (m_ynisonReporter) {
    m_ynisonReporter->stop();
  }
  if (m_ynisonClient) {
    m_ynisonClient->disconnectFromYnison();
  }
  if (m_auth && m_auth->isAuthenticated() && !m_auth->clearToken()) {
    emit statusChanged(
        QStringLiteral("Возможно, не удалось удалить сохранённый токен из системного хранилища"));
  }
}