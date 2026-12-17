#include "weatherclient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimeZone>
#include <QUrlQuery>

namespace {

QString russianError(const QByteArray &body, const QString &fallback)
{
    const QJsonObject object = QJsonDocument::fromJson(body).object();
    const QJsonValue cod = object.value(QStringLiteral("cod"));
    const bool bad = cod.isString() ? cod.toString() != QLatin1String("200")
                                    : cod.isDouble() && static_cast<int>(cod.toDouble()) != 200;
    if (!bad && !object.contains(QStringLiteral("message")))
        return {};
    if (object.contains(QStringLiteral("message")) && (bad || !cod.isUndefined() && !cod.isNull() && bad)) {
        const QString message = object.value(QStringLiteral("message")).toString();
        if (message.contains(QStringLiteral("Invalid API"), Qt::CaseInsensitive)
            || message.contains(QStringLiteral("key"), Qt::CaseInsensitive))
            return QStringLiteral("ключ OpenWeather отклонён");
        if (!message.isEmpty())
            return message.left(120);
    }
    return fallback;
}

bool httpOk(const QByteArray &body)
{
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isArray())
        return true;
    const QJsonValue cod = doc.object().value(QStringLiteral("cod"));
    if (cod.isUndefined() || cod.isNull())
        return doc.isObject() && !doc.object().isEmpty();
    if (cod.isString())
        return cod.toString() == QLatin1String("200");
    return static_cast<int>(cod.toDouble()) == 200;
}

} // namespace

WeatherClient::WeatherClient(QObject *parent)
    : QObject(parent)
{
}

void WeatherClient::setApiKey(const QString &key)
{
    m_key = key.trimmed();
}

void WeatherClient::get(const QUrl &url, const std::function<void(QByteArray, QString)> &done)
{
    QNetworkRequest request(url);
    request.setTransferTimeout(15000);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("qt_conky"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_net.get(request);
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        reply->deleteLater();
        const QByteArray body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError && body.isEmpty()) {
            done(body, QStringLiteral("нет сети"));
            return;
        }
        done(body, {});
    });
}

QUrl WeatherClient::weatherUrl(const QVariantMap &city) const
{
    QUrl url(QStringLiteral("https://api.openweathermap.org/data/2.5/weather"));
    QUrlQuery query;
    const double lat = city.value(QStringLiteral("lat")).toDouble();
    const double lon = city.value(QStringLiteral("lon")).toDouble();
    const int id = city.value(QStringLiteral("id")).toInt();
    if (qAbs(lat) > 0.0001 || qAbs(lon) > 0.0001) {
        query.addQueryItem(QStringLiteral("lat"), QString::number(lat, 'f', 6));
        query.addQueryItem(QStringLiteral("lon"), QString::number(lon, 'f', 6));
    } else if (id > 0) {
        query.addQueryItem(QStringLiteral("id"), QString::number(id));
    }
    query.addQueryItem(QStringLiteral("units"), QStringLiteral("metric"));
    query.addQueryItem(QStringLiteral("lang"), QStringLiteral("ru"));
    query.addQueryItem(QStringLiteral("appid"), m_key);
    url.setQuery(query);
    return url;
}

QVariantMap WeatherClient::cityFromGeo(const QJsonObject &object)
{
    const QString english = object.value(QStringLiteral("name")).toString();
    const QString local = object.value(QStringLiteral("local_names")).toObject()
                              .value(QStringLiteral("ru")).toString();
    QVariantMap city;
    city.insert(QStringLiteral("name"), english);
    city.insert(QStringLiteral("local_name"), local.isEmpty() ? english : local);
    city.insert(QStringLiteral("country"), object.value(QStringLiteral("country")).toString());
    city.insert(QStringLiteral("state"), object.value(QStringLiteral("state")).toString());
    city.insert(QStringLiteral("lat"), object.value(QStringLiteral("lat")).toDouble());
    city.insert(QStringLiteral("lon"), object.value(QStringLiteral("lon")).toDouble());
    return city;
}

void WeatherClient::fetch(const QVariantMap &city)
{
    const int generation = ++m_generation;
    m_city = city;
    if (m_key.isEmpty()) {
        emit ready({}, {}, QStringLiteral("нет ключа API"));
        return;
    }
    const int id = city.value(QStringLiteral("id")).toInt();
    const double lat = city.value(QStringLiteral("lat")).toDouble();
    const double lon = city.value(QStringLiteral("lon")).toDouble();
    if (id <= 0 && qAbs(lat) < 0.0001 && qAbs(lon) < 0.0001) {
        emit ready({}, {}, QStringLiteral("нет настройки"));
        return;
    }

    get(weatherUrl(city), [this, generation](QByteArray body, QString error) {
        if (generation != m_generation)
            return;
        gotCurrent(body, error);
    });
}

void WeatherClient::gotCurrent(const QByteArray &body, const QString &error)
{
    if (!error.isEmpty() || !httpOk(body)) {
        const QString message = !error.isEmpty() ? error : russianError(body, QStringLiteral("погода недоступна"));
        emit ready({}, {}, message.isEmpty() ? QStringLiteral("погода недоступна") : message);
        return;
    }

    const QJsonObject object = QJsonDocument::fromJson(body).object();
    const QJsonObject weather = object.value(QStringLiteral("weather")).toArray().at(0).toObject();
    const QJsonObject main = object.value(QStringLiteral("main")).toObject();
    const double temp = main.value(QStringLiteral("temp")).toDouble();
    const double feels = main.value(QStringLiteral("feels_like")).toDouble();
    const double wind = object.value(QStringLiteral("wind")).toObject().value(QStringLiteral("speed")).toDouble();
    const double lat = object.value(QStringLiteral("coord")).toObject().value(QStringLiteral("lat")).toDouble();
    const double lon = object.value(QStringLiteral("coord")).toObject().value(QStringLiteral("lon")).toDouble();

    QVariantMap current;
    current.insert(QStringLiteral("description"), weather.value(QStringLiteral("description")).toString());
    current.insert(QStringLiteral("icon"), weather.value(QStringLiteral("icon")).toString());
    current.insert(QStringLiteral("tempText"), QString::number(temp, 'f', 1) + QStringLiteral("°"));
    current.insert(QStringLiteral("feelsText"), QString::number(feels, 'f', 0) + QStringLiteral("°"));
    current.insert(QStringLiteral("humidity"), main.value(QStringLiteral("humidity")).toInt());
    current.insert(QStringLiteral("windText"), QString::number(wind, 'f', 1) + QStringLiteral(" м/с"));
    current.insert(QStringLiteral("lat"), lat);
    current.insert(QStringLiteral("lon"), lon);

    QVariantMap resolved = m_city;
    if (qAbs(resolved.value(QStringLiteral("lat")).toDouble()) < 0.000001)
        resolved.insert(QStringLiteral("lat"), lat);
    if (qAbs(resolved.value(QStringLiteral("lon")).toDouble()) < 0.000001)
        resolved.insert(QStringLiteral("lon"), lon);
    if (resolved.value(QStringLiteral("id")).toInt() <= 0)
        resolved.insert(QStringLiteral("id"), object.value(QStringLiteral("id")).toInt());
    const QString apiName = object.value(QStringLiteral("name")).toString();
    if (!apiName.isEmpty())
        resolved.insert(QStringLiteral("name"), apiName);
    if (resolved.value(QStringLiteral("local_name")).toString().trimmed().isEmpty() && !apiName.isEmpty())
        resolved.insert(QStringLiteral("local_name"), apiName);
    m_city = resolved;
    emit cityResolved(m_city);

    const int generation = m_generation;
    const double useLat = qAbs(m_city.value(QStringLiteral("lat")).toDouble()) > 0.000001
        ? m_city.value(QStringLiteral("lat")).toDouble() : lat;
    const double useLon = qAbs(m_city.value(QStringLiteral("lon")).toDouble()) > 0.000001
        ? m_city.value(QStringLiteral("lon")).toDouble() : lon;

    QUrl forecastUrl(QStringLiteral("https://api.openweathermap.org/data/2.5/forecast"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("lat"), QString::number(useLat, 'f', 6));
    query.addQueryItem(QStringLiteral("lon"), QString::number(useLon, 'f', 6));
    query.addQueryItem(QStringLiteral("units"), QStringLiteral("metric"));
    query.addQueryItem(QStringLiteral("lang"), QStringLiteral("ru"));
    query.addQueryItem(QStringLiteral("appid"), m_key);
    forecastUrl.setQuery(query);
    get(forecastUrl, [this, generation, current](QByteArray forecastBody, QString forecastError) {
        if (generation != m_generation)
            return;
        gotForecast(forecastBody, forecastError, current);
    });
}

void WeatherClient::gotForecast(const QByteArray &body, const QString &error, const QVariantMap &current)
{
    QVariantList days;
    if (error.isEmpty() && httpOk(body)) {
        const QJsonObject root = QJsonDocument::fromJson(body).object();
        const int offset = root.value(QStringLiteral("city")).toObject().value(QStringLiteral("timezone")).toInt();
        const QTimeZone zone = QTimeZone::fromSecondsAheadOfUtc(offset);
        const QLocale locale(QLocale::Russian, QLocale::Russia);

        struct Bucket {
            QDate date;
            double tmin = 1e9;
            double tmax = -1e9;
            double wind = 0;
            QString icon;
            int bestHour = 99;
        };
        QList<Bucket> buckets;
        const QJsonArray list = root.value(QStringLiteral("list")).toArray();
        for (const QJsonValue &value : list) {
            const QJsonObject item = value.toObject();
            const QDateTime when = QDateTime::fromSecsSinceEpoch(item.value(QStringLiteral("dt")).toInteger(), zone);
            const QDate date = when.date();
            int index = -1;
            for (int i = 0; i < buckets.size(); ++i) {
                if (buckets.at(i).date == date) {
                    index = i;
                    break;
                }
            }
            if (index < 0) {
                Bucket bucket;
                bucket.date = date;
                buckets.push_back(bucket);
                index = buckets.size() - 1;
            }
            Bucket &bucket = buckets[index];
            const QJsonObject main = item.value(QStringLiteral("main")).toObject();
            bucket.tmin = qMin(bucket.tmin, main.value(QStringLiteral("temp_min")).toDouble());
            bucket.tmax = qMax(bucket.tmax, main.value(QStringLiteral("temp_max")).toDouble());
            bucket.wind = qMax(bucket.wind, item.value(QStringLiteral("wind")).toObject().value(QStringLiteral("speed")).toDouble());
            const int hourGap = qAbs(when.time().hour() - 13);
            if (hourGap < bucket.bestHour) {
                bucket.bestHour = hourGap;
                bucket.icon = item.value(QStringLiteral("weather")).toArray().at(0).toObject()
                                  .value(QStringLiteral("icon")).toString();
            }
        }
        const int limit = qMin(4, buckets.size());
        for (int i = 0; i < limit; ++i) {
            const Bucket &bucket = buckets.at(i);
            QVariantMap day;
            day.insert(QStringLiteral("label"), locale.toString(bucket.date, QStringLiteral("ddd")));
            day.insert(QStringLiteral("icon"), bucket.icon);
            day.insert(QStringLiteral("minText"), QString::number(qRound(bucket.tmin)) + QStringLiteral("°"));
            day.insert(QStringLiteral("maxText"), QString::number(qRound(bucket.tmax)) + QStringLiteral("°"));
            day.insert(QStringLiteral("windText"), QString::number(qRound(bucket.wind)) + QStringLiteral(" м/с"));
            days.push_back(day);
        }
    }
    emit ready(current, days, {});
}

void WeatherClient::search(const QString &query)
{
    const QString text = query.trimmed();
    if (m_key.isEmpty()) {
        emit searchReady({}, QStringLiteral("нет ключа API"));
        return;
    }
    if (text.isEmpty()) {
        emit searchReady({}, QStringLiteral("введите название"));
        return;
    }

    QVariantList extra;
    bool numeric = false;
    const int asId = text.toInt(&numeric);
    if (numeric && asId > 0) {
        extra.push_back(QVariantMap{
            {QStringLiteral("local_name"), QStringLiteral("city id ") + QString::number(asId)},
            {QStringLiteral("name"), QString::number(asId)},
            {QStringLiteral("id"), asId},
            {QStringLiteral("country"), QString()},
            {QStringLiteral("state"), QString()},
            {QStringLiteral("lat"), 0},
            {QStringLiteral("lon"), 0},
        });
    }

    QUrl url(QStringLiteral("https://api.openweathermap.org/geo/1.0/direct"));
    QUrlQuery queryItems;
    queryItems.addQueryItem(QStringLiteral("q"), text);
    queryItems.addQueryItem(QStringLiteral("limit"), QStringLiteral("5"));
    queryItems.addQueryItem(QStringLiteral("appid"), m_key);
    url.setQuery(queryItems);
    const int generation = m_generation;
    get(url, [this, generation, extra](QByteArray body, QString error) {
        if (generation != m_generation && !extra.isEmpty()) {
            // Search is independent of fetch generation; always deliver.
        }
        Q_UNUSED(generation);
        if (!error.isEmpty()) {
            emit searchReady(extra, error);
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(body);
        if (doc.isObject()) {
            const QString message = russianError(body, QStringLiteral("поиск недоступен"));
            emit searchReady(extra, message.isEmpty() ? QStringLiteral("поиск недоступен") : message);
            return;
        }
        QVariantList results = extra;
        for (const QJsonValue &value : doc.array())
            results.push_back(cityFromGeo(value.toObject()));
        if (results.isEmpty())
            emit searchReady({}, QStringLiteral("ничего не найдено"));
        else
            emit searchReady(results, {});
    });
}
