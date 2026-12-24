#pragma once

#include "../Models/Track.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>

// Сериализация треков для сохранения сессий воспроизведения между
// запусками. Формат общий для станций и «Моей волны».
namespace TrackStateCodec {

QJsonObject artistToJson(const Artist &artist);

Artist artistFromJson(const QJsonObject &object);

QJsonObject albumToJson(const Album &album);

Album albumFromJson(const QJsonObject &object);

// URL потока не сохраняем: он истекает и всё равно запрашивается заново.
QJsonObject trackToJson(const Track &track);

Track trackFromJson(const QJsonObject &object);

QJsonArray tracksToJson(const QList<Track> &tracks);

QList<Track> tracksFromJson(const QJsonValue &value);

} // namespace TrackStateCodec
