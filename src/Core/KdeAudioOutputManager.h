#pragma once

#include <QAudioDevice>
#include <QList>
#include <QObject>
#include <QPointer>

class QMediaDevices;
class PlaybackController;
class PlayerService;

class KdeAudioOutputManager : public QObject {
  Q_OBJECT

  Q_PROPERTY(QString currentDeviceDescription READ currentDeviceDescription NOTIFY currentDeviceChanged)
  Q_PROPERTY(QList<QString> availableDeviceNames READ availableDeviceNames NOTIFY audioOutputsUpdated)

public:
  explicit KdeAudioOutputManager(PlaybackController *playbackController,
                                 PlayerService *playerService,
                                 QObject *parent = nullptr);
  ~KdeAudioOutputManager() override;

  QList<QAudioDevice> availableDevices() const;
  QList<QString> availableDeviceNames() const;

  QAudioDevice currentDevice() const;
  QString currentDeviceDescription() const;
  QByteArray currentDeviceId() const;

public slots:
  void setDevice(const QAudioDevice &device);
  void setDeviceById(const QByteArray &id);
  void setDeviceByName(const QString &description);
  void setDeviceByIndex(int index);

signals:
  void currentDeviceChanged();
  void audioOutputsUpdated();
  void headphonesDisconnected();

private slots:
  void onAudioOutputsChanged();

private:
  PlaybackController *m_playbackController = nullptr;
  PlayerService *m_playerService = nullptr;
  QMediaDevices *m_mediaDevices = nullptr;

  QByteArray m_activeDeviceId;
  QString m_activeDeviceDescription;
  bool m_hasInitialDevice = false;
};
