#include "../src/Core/MyWaveSessionStore.h"
#include "../src/Queue/QueueService.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class MyWaveSessionTest : public QObject {
  Q_OBJECT

private slots:
  void saveLoadRoundTrip();
  void listOnlySessionDropsPlayback();
  void playbackTrackResolvesQueueIndex();
  void invalidJsonAndVersionAreIgnored();
  void corruptedQueueKeepsTrackList();
  void unknownBatchIdsAreDropped();
  void clearRemovesBothKeys();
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

SavedMyWaveSession makeSession() {
  SavedMyWaveSession state;
  state.valid = true;
  state.accountUid = QStringLiteral("12345");
  state.tracks = {makeTrack(QStringLiteral("track-1"), QStringLiteral("Первый")),
                  makeTrack(QStringLiteral("track-2"), QStringLiteral("Второй")),
                  makeTrack(QStringLiteral("track-3"), QStringLiteral("Третий"))};
  state.trackBatches.insert(QStringLiteral("track-1"), QStringLiteral("batch-1"));
  state.trackBatches.insert(QStringLiteral("track-2"), QStringLiteral("batch-2"));
  state.trackBatches.insert(QStringLiteral("track-3"), QStringLiteral("batch-2"));
  state.recentTrackIds = {QStringLiteral("track-1"), QStringLiteral("track-2")};

  state.queueActive = true;
  state.queue = {state.tracks.at(0), state.tracks.at(1)};
  state.originalQueue = state.queue;
  state.currentIndex = 1;
  state.repeatMode = QueueService::RepeatAll;
  state.shuffleEnabled = true;
  state.currentTrackId = QStringLiteral("track-2");
  state.positionMs = 42000;
  return state;
}

} // namespace

void MyWaveSessionTest::saveLoadRoundTrip() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QSettings settings(settingsPath(dir), QSettings::IniFormat);

  const SavedMyWaveSession original = makeSession();
  MyWaveSessionStore::save(settings, original);
  MyWaveSessionStore::savePlayback(settings, original.currentTrackId, original.positionMs);

  QSettings loadedSettings(settingsPath(dir), QSettings::IniFormat);
  const SavedMyWaveSession loaded = MyWaveSessionStore::load(loadedSettings);

  QVERIFY(loaded.valid);
  QCOMPARE(loaded.accountUid, original.accountUid);
  QCOMPARE(loaded.tracks.size(), 3);
  QCOMPARE(loaded.tracks.at(2).title, QStringLiteral("Третий"));
  QCOMPARE(loaded.trackBatches.value(QStringLiteral("track-2")), QStringLiteral("batch-2"));
  QCOMPARE(loaded.recentTrackIds, original.recentTrackIds);
  QVERIFY(loaded.queueActive);
  QCOMPARE(loaded.queue.size(), 2);
  QCOMPARE(loaded.originalQueue.size(), 2);
  QCOMPARE(loaded.currentIndex, 1);
  QCOMPARE(loaded.currentTrackId, QStringLiteral("track-2"));
  QCOMPARE(loaded.positionMs, qint64(42000));
  QCOMPARE(loaded.repeatMode, int(QueueService::RepeatAll));
  QVERIFY(loaded.shuffleEnabled);
}

void MyWaveSessionTest::listOnlySessionDropsPlayback() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    QSettings settings(settingsPath(dir), QSettings::IniFormat);
    SavedMyWaveSession state = makeSession();
    MyWaveSessionStore::save(settings, state);
    MyWaveSessionStore::savePlayback(settings, QStringLiteral("track-2"), 5000);

    state.queueActive = false;
    state.queue.clear();
    state.originalQueue.clear();
    state.currentIndex = -1;
    state.currentTrackId.clear();
    state.positionMs = 0;
    MyWaveSessionStore::save(settings, state);
  }

  QSettings loadedSettings(settingsPath(dir), QSettings::IniFormat);
  QVERIFY(!loadedSettings.contains(QStringLiteral("mywave/lastPlayback")));

  const SavedMyWaveSession loaded = MyWaveSessionStore::load(loadedSettings);
  QVERIFY(loaded.valid);
  QCOMPARE(loaded.tracks.size(), 3);
  QVERIFY(!loaded.queueActive);
  QVERIFY(loaded.queue.isEmpty());
}

void MyWaveSessionTest::playbackTrackResolvesQueueIndex() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QSettings settings(settingsPath(dir), QSettings::IniFormat);

  SavedMyWaveSession state = makeSession();
  state.currentIndex = 0;
  state.currentTrackId = QStringLiteral("track-1");
  MyWaveSessionStore::save(settings, state);
  MyWaveSessionStore::savePlayback(settings, QStringLiteral("track-2"), 90000);

  QSettings loadedSettings(settingsPath(dir), QSettings::IniFormat);
  const SavedMyWaveSession loaded = MyWaveSessionStore::load(loadedSettings);

  QVERIFY(loaded.valid);
  QCOMPARE(loaded.currentIndex, 1);
  QCOMPARE(loaded.currentTrackId, QStringLiteral("track-2"));
  QCOMPARE(loaded.positionMs, qint64(90000));
}

void MyWaveSessionTest::invalidJsonAndVersionAreIgnored() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    QSettings settings(settingsPath(dir), QSettings::IniFormat);
    settings.setValue(QStringLiteral("mywave/last"), QStringLiteral("{"));
  }

  QSettings invalidSettings(settingsPath(dir), QSettings::IniFormat);
  QVERIFY(!MyWaveSessionStore::load(invalidSettings).valid);

  {
    QSettings settings(settingsPath(dir), QSettings::IniFormat);
    QJsonObject object;
    object.insert(QStringLiteral("version"), 99);
    object.insert(QStringLiteral("accountUid"), QStringLiteral("12345"));
    settings.setValue(QStringLiteral("mywave/last"),
                      QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)));
  }

  QSettings oldVersionSettings(settingsPath(dir), QSettings::IniFormat);
  QVERIFY(!MyWaveSessionStore::load(oldVersionSettings).valid);
}

void MyWaveSessionTest::corruptedQueueKeepsTrackList() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    QSettings settings(settingsPath(dir), QSettings::IniFormat);
    QJsonObject object = MyWaveSessionStore::toJson(makeSession());
    object.insert(QStringLiteral("currentIndex"), 50);
    settings.setValue(QStringLiteral("mywave/last"),
                      QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)));
  }

  QSettings loadedSettings(settingsPath(dir), QSettings::IniFormat);
  const SavedMyWaveSession loaded = MyWaveSessionStore::load(loadedSettings);

  QVERIFY(loaded.valid);
  QCOMPARE(loaded.tracks.size(), 3);
  QVERIFY(!loaded.queueActive);
  QVERIFY(loaded.queue.isEmpty());
}

void MyWaveSessionTest::unknownBatchIdsAreDropped() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    QSettings settings(settingsPath(dir), QSettings::IniFormat);
    SavedMyWaveSession state = makeSession();
    state.trackBatches.insert(QStringLiteral("track-unknown"), QStringLiteral("batch-x"));
    state.trackBatches.insert(QStringLiteral("track-1"), QString());
    MyWaveSessionStore::save(settings, state);
  }

  QSettings loadedSettings(settingsPath(dir), QSettings::IniFormat);
  const SavedMyWaveSession loaded = MyWaveSessionStore::load(loadedSettings);

  QVERIFY(loaded.valid);
  QVERIFY(!loaded.trackBatches.contains(QStringLiteral("track-unknown")));
  QVERIFY(!loaded.trackBatches.contains(QStringLiteral("track-1")));
  QCOMPARE(loaded.trackBatches.value(QStringLiteral("track-2")), QStringLiteral("batch-2"));
}

void MyWaveSessionTest::clearRemovesBothKeys() {
  QTemporaryDir dir;
  QVERIFY(dir.isValid());

  {
    QSettings settings(settingsPath(dir), QSettings::IniFormat);
    MyWaveSessionStore::save(settings, makeSession());
    MyWaveSessionStore::savePlayback(settings, QStringLiteral("track-2"), 1000);
    MyWaveSessionStore::clear(settings);
  }

  QSettings loadedSettings(settingsPath(dir), QSettings::IniFormat);
  QVERIFY(!MyWaveSessionStore::load(loadedSettings).valid);
  QVERIFY(!loadedSettings.contains(QStringLiteral("mywave/last")));
  QVERIFY(!loadedSettings.contains(QStringLiteral("mywave/lastPlayback")));
}

QTEST_GUILESS_MAIN(MyWaveSessionTest)

#include "tst_my_wave_session.moc"
