#include <QSignalSpy>
#include <QTest>

#include "src/Player/PlayerService.h"

class TestPlaybackRate : public QObject {
  Q_OBJECT

private slots:
  void testPlaybackRate();
};

void TestPlaybackRate::testPlaybackRate() {
  PlayerService player;
  QCOMPARE(player.playbackRate(), 1.0);

  QSignalSpy spy(&player, &PlayerService::playbackRateChanged);
  player.setPlaybackRate(1.25);
  QCOMPARE(player.playbackRate(), 1.25);
  QCOMPARE(spy.count(), 1);

  // Clamping test
  player.setPlaybackRate(5.0);
  QCOMPARE(player.playbackRate(), 2.5);

  player.setPlaybackRate(0.1);
  QCOMPARE(player.playbackRate(), 0.5);
}

QTEST_MAIN(TestPlaybackRate)
#include "tst_stage3_services.moc"
