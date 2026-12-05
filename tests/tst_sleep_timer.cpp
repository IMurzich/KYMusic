#include "../src/Core/SleepTimerService.h"
#include "../src/Playback/PlaybackController.h"
#include "../src/Player/PlayerService.h"
#include "../src/Queue/QueueService.h"
#include "../src/Yandex/Catalog/TrackService.h"
#include "../src/Core/AudioQualityController.h"
#include "../src/Yandex/Catalog/CensorService.h"
#include "../src/Yandex/Auth/YandexAuth.h"

#include <QtTest>

class SleepTimerTest : public QObject {
  Q_OBJECT

private slots:
  void testTimerModes();
  void testTimerStartStop();
};

void SleepTimerTest::testTimerModes() {
  YandexAuth auth;
  TrackService trackService(&auth);
  PlayerService playerService;
  QueueService queueService;
  AudioQualityController qualityController;
  CensorService censorService;

  PlaybackController playbackController(
      &trackService,
      &playerService,
      &queueService,
      &qualityController,
      &censorService
  );

  SleepTimerService timer(&playbackController, &playerService);

  QCOMPARE(timer.isActive(), false);
  QCOMPARE(timer.mode(), SleepTimerService::Off);

  timer.startTimer(15);
  QCOMPARE(timer.isActive(), true);
  QCOMPARE(timer.mode(), SleepTimerService::Minutes15);
  QCOMPARE(timer.remainingSeconds(), 15 * 60);

  timer.startEndOfTrackTimer();
  QCOMPARE(timer.isActive(), true);
  QCOMPARE(timer.mode(), SleepTimerService::EndOfTrack);

  timer.stopTimer();
  QCOMPARE(timer.isActive(), false);
  QCOMPARE(timer.mode(), SleepTimerService::Off);
}

void SleepTimerTest::testTimerStartStop() {
  YandexAuth auth;
  TrackService trackService(&auth);
  PlayerService playerService;
  QueueService queueService;
  AudioQualityController qualityController;
  CensorService censorService;

  PlaybackController playbackController(
      &trackService,
      &playerService,
      &queueService,
      &qualityController,
      &censorService
  );

  SleepTimerService timer(&playbackController, &playerService);

  timer.startTimer(30);
  QCOMPARE(timer.mode(), SleepTimerService::Minutes30);
  QVERIFY(!timer.statusText().isEmpty());

  timer.stopTimer();
  QCOMPARE(timer.remainingSeconds(), 0);
  QCOMPARE(timer.statusText(), QStringLiteral("Выключен"));
}

QTEST_MAIN(SleepTimerTest)
#include "tst_sleep_timer.moc"
