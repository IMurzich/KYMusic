#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <functional>
#include <memory>

#include "../MediaControls/SystemMediaControls.h"
#include "../Models/Track.h"
#include "../Queue/QueueService.h"

class PlayerService;
class TrackService;
class TrackCache;
class StreamProxy;
class AudioQualityController;
class CensorService;
class OfflineCacheService;
class QNetworkAccessManager;
class QNetworkReply;

namespace Playback {
class Preloader;
}

class PlaybackController : public QObject {
  Q_OBJECT

public:
  enum PlaybackState {
    Idle,
    Loading,
    Playing,
    Paused,
    Stopped,
    Error
  };

  Q_ENUM(PlaybackState)

  explicit PlaybackController(
      TrackService *trackService,
      PlayerService *playerService,
      QueueService *queueService,
      AudioQualityController *qualityController,
      CensorService *censorService,
      QObject *parent = nullptr);

  Track currentTrack() const;
  PlaybackState state() const;
  QueueService *queueService() const;
  SystemMediaControls *systemMediaControls() const;

  // Кэш скачанных стримов и предзагрузка: настройками и интерфейсом
  // управляет PreloadController.
  TrackCache *trackCache() const;
  Playback::Preloader *preloader() const;
  OfflineCacheService *offlineCacheService() const;
  void setOfflineCacheService(OfflineCacheService *service);

  // Кодек и битрейт текущего стрима (для отображения качества).
  QString currentCodec() const;
  int currentBitrate() const;

  void playTrack(const Track &track);

  void playFromSource(
      const QList<Track> &tracks,
      int index,
      const QString &sourceTitle = {},
      const QString &sourceType = {});

  void playQueue();
  bool playQueueTrack(int index);
  void playCurrent();

  // Восстанавливает очередь и текущий трек в состоянии паузы: звук не
  // запускается, позиция применится при первом resume().
  void restoreQueuePaused(const QueueService::State &queueState, qint64 positionMs);
  bool hasPendingRestore() const;
  qint64 pendingRestorePositionMs() const;
  qint64 playbackPositionMs() const;

  void pause();
  void resume();
  void stop();
  void seek(qint64 positionMs);

  bool next();
  bool previous();

  void setRepeatMode(QueueService::RepeatMode mode);
  QueueService::RepeatMode repeatMode() const;
  void cycleRepeatMode();

  bool shuffleEnabled() const;
  void setShuffleEnabled(bool enabled);
  void toggleShuffle();

  // UID-провайдер для отправки статистики прослушивания.
  void setUidProvider(const std::function<QString()> &provider);

signals:
  void playlistExhausted(
      const QString &sourceType,
      const QString &sourceTitle);

  // Пользователь явно запросил воспроизведение — отложенное восстановление
  // сохранённой станции при старте больше не нужно.
  void playbackRequested();

  void currentTrackChanged();
  void stateChanged();
  void positionChanged();

  void playbackError(const QString &message);

  void repeatModeChanged();
  void shuffleChanged();
  void streamQualityInfoChanged();
  void raiseRequested();

  // Пользователь нажал «далее» на системном пульте управления (MPRIS,
  // медиаклавиши, уведомление): обрабатывает AppController, чтобы
  // сработали фидбек и добор партии станции и «Моей волны».
  void nextRequested();

  // Пользователь изменил громкость через системный пульт (MPRIS):
  // применяет AppController, чтобы значение сохранилось в настройках.
  void volumeRequested(double volume);

private:
  void setState(PlaybackState state);

  void handlePlaybackFinished();
  void playTrackInternal(const Track &track, qint64 startPositionMs);

  // Воспроизведение трека из кэша: без обращения к сети.
  void playCachedFile(const Track &track, const QString &path, qint64 startPositionMs);

  // Пора ли переходить в следующий трек перекрёстным затуханием, и сам
  // переход: заводим следующий трек до того, как текущий доиграет. Трек из
  // кэша играет с диска, нескачанный — потоком из сети.
  void checkCrossfade();
  void beginCrossfade(const Track &nextTrack, const QString &path);
  void beginStreamedCrossfade(const Track &nextTrack, StreamProxy *proxy);

  // Общая часть перехода: отчёт за уходящий трек, смена текущего трека и
  // его метаданных.
  void switchToTrack(const Track &nextTrack);

  // Поток следующего трека под предстоящий переход: запрос URL, прокси и
  // сброс, если трек сменился.
  void requestCrossfadeStream(const Track &nextTrack);
  void startCrossfadeStream(const QString &trackId, const QString &streamUrl);
  void resetCrossfadeStream();

  // Прокси для аудио-потока: тем же путём идут и играющий трек, и
  // подготовленный к переходу.
  StreamProxy *openStreamProxy(const QString &streamUrl);

  // Отпускает прокси: голос, который из него читал, уже получил новый
  // источник или остановлен.
  void retireProxy(StreamProxy *&proxy);

  QString currentQuality() const;

  // Что держать готовым: очередь после текущего трека.
  void updatePreloadWindow();

  // Заменён ли бы этот трек на версию без цензуры: такие в кэш не годятся.
  bool wouldReplaceForCensor(const Track &track) const;

  void handleStreamUrl(
      const QString &trackId,
      const QString &url);

  bool playQueueCurrentTrack();

  void setupSystemMediaControls();

  void fetchCurrentCover();

  void playStream(
      const QString &trackId,
      const QString &streamUrl,
      qint64 startPositionMs);

  void startStreamProxy(
      const QString &trackId,
      QNetworkReply *reply);

  void abortStreamProxy();

  void releaseStaleProxies();

  void maybeReportPlayback();
  void resetReportState();

  ~PlaybackController() override;

private:
  TrackService *m_trackService = nullptr;
  PlayerService *m_playerService = nullptr;
  QueueService *m_queueService = nullptr;
  AudioQualityController *m_qualityController = nullptr;
  CensorService *m_censorService = nullptr;

  Track m_currentTrack;
  PlaybackState m_state = Idle;
  QString m_currentCodec;
  int m_currentBitrate = 0;

  // Отложенное восстановление: очередь уже в QueueService, а источник
  // загрузится только по явному resume().
  QString m_pendingRestoreTrackId;
  qint64 m_pendingRestorePositionMs = -1;

  // Начальная позиция для только что запрошенного источника (в том числе
  // асинхронно пришедшего URL потока).
  QString m_pendingStartTrackId;
  qint64 m_pendingStartPositionMs = 0;

  // Подстраховка: если QMediaPlayer не применил позицию до play(),
  // досылаем seek после фактического старта трека.
  QString m_startSeekTrackId;
  qint64 m_startSeekPositionMs = -1;

  std::unique_ptr<SystemMediaControls> m_systemMediaControls;

  QNetworkAccessManager *m_coverNetwork = nullptr;
  QNetworkAccessManager *m_streamNetwork = nullptr;

  std::unique_ptr<TrackCache> m_trackCache;
  Playback::Preloader *m_preloader = nullptr;

  // Проверка «пора переходить» и признак идущего перехода.
  QTimer m_crossfadeTimer;
  bool m_crossfading = false;
  QString m_pendingCoverUri;

  // Буферизованные сетевые потоки (обход TLS-проблем FFmpeg на macOS).
  // Старые прокси не удаляются сразу: ffmpeg может ещё читать из них
  // в своём потоке. Гарантированно освобождаются при destroy() и
  // при старте реального воспроизведения следующего трека.
  //
  // Потоков одновременно может быть три: у играющего голоса, у уходящего
  // (доигрывает затухание) и у следующего трека, который готовится к
  // переходу.
  StreamProxy *m_streamProxy = nullptr;
  StreamProxy *m_fadingProxy = nullptr;
  StreamProxy *m_incomingProxy = nullptr;
  QList<StreamProxy *> m_staleProxies;
  QString m_pendingStreamTrackId;

  // Для какого трека уже запрошен поток под предстоящий переход: чтобы не
  // спрашивать URL заново на каждой проверке.
  QString m_crossfadeRequestTrackId;

  // Отправка статистики прослушивания.
  std::function<QString()> m_uidProvider;
  bool m_reportSubmitted = false;

  OfflineCacheService *m_offlineCacheService = nullptr;
};