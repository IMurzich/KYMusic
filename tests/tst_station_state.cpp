#include "../src/Core/StationStateStore.h"
#include "../src/Queue/QueueService.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <KConfig>
#include <KConfigGroup>
#include <QTemporaryDir>
#include <QtTest>

class StationStateTest : public QObject {
  Q_OBJECT

private slots:
  void saveLoadRoundTrip();
  void playbackTrackResolvesQueueIndex();
  void invalidJsonIsIgnored();
  void missingFieldsAreIgnored();
  void clearRemovesBothKeys();
  void saveEnabledFlag();
  void queueRestoreState();
  void queueAppendKeepsIndexWithShuffle();
};

namespace {

Track makeTrack(const QString &id, const QString &title, int durationMs = 180000) {
  Track track;
  track.id = id;
  track.title = title;
  track.durationMs = durationMs;

  Artist artist;
  artist.id = QStringLiteral("artist-1");
  artist.name = QStringLiteral("Исполнитель");
  track.artists.append(artist);

  Album album;
  album.id = QStringLiteral("album-1");
  album.title = QStringLiteral("Альбом");
  album.type = QStringLiteral("album");
  track.albums.append(album);

  return track;
}

QString settingsPath(const QTemporaryDir &dir) {
  return dir.filePath(QStringLiteral("state.ini"));
}

SavedStationState makeState() {
  SavedStationState state;
  state.valid = true;
  state.accountUid = QStringLiteral("12345");
  state.type = QStringLiteral("genre");
  state.tag = QStringLiteral("rock");
  state.title = QStringLiteral("Рок");
  state.queue = {makeTrack(QStringLiteral("track-1"), QStringLiteral("Первый")),
                 makeTrack(QStringLiteral("track-2"), QStringLiteral("Второй"))};
  state.originalQueue = state.queue;
  state.currentIndex = 1;
  state.repeatMode = QueueService::RepeatAll;
  state.shuffleEnabled = false;
  state.currentTrackId = QStringLiteral("track-2");
  state.positionMs = 42000;
  return state;
}

} // namespace

void StationStateTest::saveLoadRoundTrip() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  KConfig config(settingsPath(dir), KConfig::SimpleConfig);
  KConfigGroup settings(&config, QStringLiteral("stations"));

  const SavedStationState original = makeState();
  StationStateStore::save(settings, original);
  StationStateStore::savePlayback(settings, original.currentTrackId, original.positionMs);

  KConfig loadedConfig(settingsPath(dir), KConfig::SimpleConfig);
  KConfigGroup loadedSettings(&loadedConfig, QStringLiteral("stations"));
  const SavedStationState loaded = StationStateStore::load(loadedSettings);

  QVERIFY(loaded.valid);
  QCOMPARE(loaded.accountUid, original.accountUid);
  QCOMPARE(loaded.type, original.type);
  QCOMPARE(loaded.tag, original.tag);
  QCOMPARE(loaded.title, original.title);
  QCOMPARE(loaded.currentIndex, 1);
  QCOMPARE(loaded.currentTrackId, QStringLiteral("track-2"));
  QCOMPARE(loaded.positionMs, qint64(42000));
  QCOMPARE(loaded.queue.size(), 2);
  QCOMPARE(loaded.queue.at(0).title, QStringLiteral("Первый"));
  QCOMPARE(loaded.queue.at(1).artists.first().name, QStringLiteral("Исполнитель"));
  QCOMPARE(loaded.queue.at(1).albums.first().type, QStringLiteral("album"));
  QCOMPARE(loaded.repeatMode, int(QueueService::RepeatAll));
}

void StationStateTest::playbackTrackResolvesQueueIndex() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  KConfig config(settingsPath(dir), KConfig::SimpleConfig);
  KConfigGroup settings(&config, QStringLiteral("stations"));

  SavedStationState state = makeState();
  state.currentIndex = 0;
  StationStateStore::save(settings, state);
  StationStateStore::savePlayback(settings, QStringLiteral("track-2"), 90000);

  KConfig loadedConfig(settingsPath(dir), KConfig::SimpleConfig);
  KConfigGroup loadedSettings(&loadedConfig, QStringLiteral("stations"));
  const SavedStationState loaded = StationStateStore::load(loadedSettings);

  QVERIFY(loaded.valid);
  QCOMPARE(loaded.currentIndex, 1);
  QCOMPARE(loaded.currentTrackId, QStringLiteral("track-2"));
  QCOMPARE(loaded.positionMs, qint64(90000));
}

void StationStateTest::invalidJsonIsIgnored() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    KConfig config(settingsPath(dir), KConfig::SimpleConfig);
    KConfigGroup settings(&config, QStringLiteral("stations"));
    settings.writeEntry(QStringLiteral("last"), QStringLiteral("{"));
    settings.sync();
  }

  KConfig loadedConfig(settingsPath(dir), KConfig::SimpleConfig);
  KConfigGroup loadedSettings(&loadedConfig, QStringLiteral("stations"));
  QVERIFY(!StationStateStore::load(loadedSettings).valid);
}

void StationStateTest::missingFieldsAreIgnored() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    KConfig config(settingsPath(dir), KConfig::SimpleConfig);
    KConfigGroup settings(&config, QStringLiteral("stations"));
    QJsonObject object;
    object.insert(QStringLiteral("version"), 1);
    object.insert(QStringLiteral("type"), QStringLiteral("genre"));
    settings.writeEntry(
        QStringLiteral("last"),
        QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)));
    settings.sync();
  }

  KConfig loadedConfig(settingsPath(dir), KConfig::SimpleConfig);
  KConfigGroup loadedSettings(&loadedConfig, QStringLiteral("stations"));
  QVERIFY(!StationStateStore::load(loadedSettings).valid);
}

void StationStateTest::clearRemovesBothKeys() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    KConfig config(settingsPath(dir), KConfig::SimpleConfig);
    KConfigGroup settings(&config, QStringLiteral("stations"));
    StationStateStore::save(settings, makeState());
    StationStateStore::savePlayback(settings, QStringLiteral("track-2"), 1000);
    StationStateStore::clear(settings);
  }

  KConfig loadedConfig(settingsPath(dir), KConfig::SimpleConfig);
  KConfigGroup loadedSettings(&loadedConfig, QStringLiteral("stations"));
  QVERIFY(!StationStateStore::load(loadedSettings).valid);
  QVERIFY(!loadedSettings.hasKey(QStringLiteral("last")));
  QVERIFY(!loadedSettings.hasKey(QStringLiteral("lastPlayback")));
}

void StationStateTest::saveEnabledFlag() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    KConfig config(settingsPath(dir), KConfig::SimpleConfig);
    KConfigGroup settings(&config, QStringLiteral("stations"));
    QVERIFY(StationStateStore::isSaveEnabled(settings));
    StationStateStore::setSaveEnabled(settings, false);
  }

  {
    KConfig config(settingsPath(dir), KConfig::SimpleConfig);
    KConfigGroup settings(&config, QStringLiteral("stations"));
    QVERIFY(!StationStateStore::isSaveEnabled(settings));
  }
}

void StationStateTest::queueRestoreState() {
  QueueService queue;
  QueueService::State state;
  state.tracks = {makeTrack(QStringLiteral("track-1"), QStringLiteral("Первый")),
                  makeTrack(QStringLiteral("track-2"), QStringLiteral("Второй"))};
  state.originalTracks = state.tracks;
  state.currentIndex = 1;
  state.sourceTitle = QStringLiteral("Станция: Рок");
  state.sourceType = QStringLiteral("station");
  state.repeatMode = QueueService::RepeatAll;
  state.shuffleEnabled = true;

  queue.restoreState(state);

  QCOMPARE(queue.count(), 2);
  QCOMPARE(queue.currentIndex(), 1);
  QCOMPARE(queue.currentTrack().id, QStringLiteral("track-2"));
  QCOMPARE(queue.sourceType(), QStringLiteral("station"));
  QCOMPARE(queue.sourceTitle(), QStringLiteral("Станция: Рок"));
  QCOMPARE(queue.repeatMode(), QueueService::RepeatAll);
  QCOMPARE(queue.shuffleEnabled(), true);
}

void StationStateTest::queueAppendKeepsIndexWithShuffle() {
  QueueService queue;
  QueueService::State state;
  state.tracks = {makeTrack(QStringLiteral("track-1"), QStringLiteral("Первый")),
                  makeTrack(QStringLiteral("track-2"), QStringLiteral("Второй"))};
  state.originalTracks = state.tracks;
  state.currentIndex = 1;
  state.sourceTitle = QStringLiteral("Волна по «Тест»");
  state.sourceType = QStringLiteral("station");
  state.shuffleEnabled = true;

  queue.restoreState(state);
  queue.addTrack(makeTrack(QStringLiteral("track-3"), QStringLiteral("Третий")));

  QCOMPARE(queue.count(), 3);
  QCOMPARE(queue.currentIndex(), 1);
  QCOMPARE(queue.currentTrack().id, QStringLiteral("track-2"));
  QCOMPARE(queue.trackAt(2).id, QStringLiteral("track-3"));
}

QTEST_GUILESS_MAIN(StationStateTest)

#include "tst_station_state.moc"
