#include <QSignalSpy>
#include <QTest>

#include "src/MediaControls/SystemMediaControls.h"
#include "src/Player/PlayerService.h"

namespace {

// Минимальная платформенная реализация: запоминает последнюю громкость,
// которую приложение отдало наружу.
class FakeMediaControls : public SystemMediaControls {
public:
  double lastPlatformVolume = -1.0;
  int platformVolumeCalls = 0;

protected:
  void platformSetEnabled(bool) override {}
  void platformSetMetadata(const Metadata &) override {}
  void platformSetPlaybackStatus(PlaybackStatus) override {}
  void platformSetPosition(qint64) override {}
  void platformSetDuration(qint64) override {}
  void platformSetVolume(double volume) override {
    lastPlatformVolume = volume;
    ++platformVolumeCalls;
  }
};

} // namespace

class TestPlaybackRate : public QObject {
  Q_OBJECT

private slots:
  void testPlaybackRate();
  void testMediaControlsVolume();
};

void TestPlaybackRate::testMediaControlsVolume() {
  FakeMediaControls controls;
  QCOMPARE(controls.volume(), 1.0);

  controls.setVolume(0.4);
  QCOMPARE(controls.volume(), 0.4);
  QCOMPARE(controls.lastPlatformVolume, 0.4);
  QCOMPARE(controls.platformVolumeCalls, 1);

  // Повтор того же значения не дёргает платформу лишний раз.
  controls.setVolume(0.4);
  QCOMPARE(controls.platformVolumeCalls, 1);

  // Выход за границы и нечисловые значения отсекаются.
  controls.setVolume(1.5);
  QCOMPARE(controls.volume(), 1.0);
  controls.setVolume(-0.3);
  QCOMPARE(controls.volume(), 0.0);
  controls.setVolume(qQNaN());
  QCOMPARE(controls.volume(), 0.0);
  QCOMPARE(controls.platformVolumeCalls, 3);
}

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
