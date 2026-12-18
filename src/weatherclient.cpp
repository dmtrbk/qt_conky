#include "weatherclient.h"

#include <QtNumeric>

#include <cmath>

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimeZone>
#include <QUrlQuery>

namespace {

QString compass(double degrees)
{
    if (!qIsFinite(degrees))
        return {};
    double deg = std::fmod(degrees, 360.0);
    if (deg < 0.0)
        deg += 360.0;
    static const QString names[] = {
        QStringLiteral("С"), QStringLiteral("СВ"), QStringLiteral("В"), QStringLiteral("ЮВ"),
        QStringLiteral("Ю"), QStringLiteral("ЮЗ"), QStringLiteral("З"), QStringLiteral("СЗ"),
    };
    const int index = static_cast<int>(std::floor((deg + 22.5) / 45.0)) % 8;
    return names[index];
}

QString windLine(double speed, int digits, const QJsonValue &degrees)
{
    QString text = QString::number(speed, 'f', digits) + QStringLiteral(" м/с");
    if (degrees.isDouble() || degrees.isString()) {
        const QString dir = compass(degrees.toDouble());
        if (!dir.isEmpty())
            text += QLatin1Char(' ') + dir;
    }
    return text;
}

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

QString wmoText(int code)
{
    // Те же формулировки, что в VoiceAssistant/skills/weather.py.
    switch (code) {
    case 0: return QStringLiteral("ясно");
    case 1: return QStringLiteral("в основном ясно");
    case 2: return QStringLiteral("переменная облачность");
    case 3: return QStringLiteral("пасмурно");
    case 45: return QStringLiteral("туман");
    case 48: return QStringLiteral("изморозь и туман");
    case 51: return QStringLiteral("слабая морось");
    case 53: return QStringLiteral("умеренная морось");
    case 55: return QStringLiteral("плотная морось");
    case 56: return QStringLiteral("ледяная морось");
    case 57: return QStringLiteral("густая ледяная морось");
    case 61: return QStringLiteral("небольшой дождь");
    case 63: return QStringLiteral("умеренный дождь");
    case 65: return QStringLiteral("сильный дождь");
    case 66: return QStringLiteral("ледяной дождь");
    case 67: return QStringLiteral("сильный ледяной дождь");
    case 71: return QStringLiteral("небольшой снегопад");
    case 73: return QStringLiteral("умеренный снегопад");
    case 75: return QStringLiteral("сильный снегопад");
    case 77: return QStringLiteral("снежные зерна");
    case 80: return QStringLiteral("кратковременный дождь");
    case 81: return QStringLiteral("умеренный ливень");
    case 82: return QStringLiteral("сильный ливень");
    case 85: return QStringLiteral("кратковременный снегопад");
    case 86: return QStringLiteral("сильный снегопад");
    case 95: return QStringLiteral("гроза");
    case 96: return QStringLiteral("гроза с небольшим градом");
    case 99: return QStringLiteral("гроза с сильным градом");
    default: return QStringLiteral("переменная облачность");
    }
}

QString wmoIcon(int code, bool day)
{
    const char *base = "03";
    switch (code) {
    case 0: base = "01"; break;
    case 1: base = "02"; break;
    case 2: base = "03"; break;
    case 3: base = "04"; break;
    case 45:
    case 48: base = "50"; break;
    case 51:
    case 53:
    case 55:
    case 56:
    case 57:
    case 80:
    case 81:
    case 82: base = "09"; break;
    case 61:
    case 63:
    case 65:
    case 66:
    case 67: base = "10"; break;
    case 71:
    case 73:
    case 75:
    case 77:
    case 85:
    case 86: base = "13"; break;
    case 95:
    case 96:
    case 99: base = "11"; break;
    default: break;
    }
    return QString::fromLatin1(base) + (day ? QLatin1Char('d') : QLatin1Char('n'));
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

void WeatherClient::setSource(const QString &source)
{
    m_source = source == QLatin1String("openweather")
        ? QStringLiteral("openweather")
        : QStringLiteral("open-meteo");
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
    if (m_source != QLatin1String("openweather")) {
        fetchOpenMeteo(generation);
        return;
    }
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
    const QJsonObject windObject = object.value(QStringLiteral("wind")).toObject();
    const double wind = windObject.value(QStringLiteral("speed")).toDouble();
    const double lat = object.value(QStringLiteral("coord")).toObject().value(QStringLiteral("lat")).toDouble();
    const double lon = object.value(QStringLiteral("coord")).toObject().value(QStringLiteral("lon")).toDouble();

    QVariantMap current;
    current.insert(QStringLiteral("description"), weather.value(QStringLiteral("description")).toString());
    current.insert(QStringLiteral("icon"), weather.value(QStringLiteral("icon")).toString());
    current.insert(QStringLiteral("tempText"), QString::number(temp, 'f', 1) + QStringLiteral("°"));
    current.insert(QStringLiteral("feelsText"), QString::number(feels, 'f', 0) + QStringLiteral("°"));
    current.insert(QStringLiteral("humidity"), main.value(QStringLiteral("humidity")).toInt());
    current.insert(QStringLiteral("windText"), windLine(wind, 1, windObject.value(QStringLiteral("deg"))));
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
            QJsonValue windDeg;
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
            const QJsonObject itemWind = item.value(QStringLiteral("wind")).toObject();
            const double itemSpeed = itemWind.value(QStringLiteral("speed")).toDouble();
            if (itemSpeed >= bucket.wind) {
                bucket.wind = itemSpeed;
                if (itemWind.contains(QStringLiteral("deg")))
                    bucket.windDeg = itemWind.value(QStringLiteral("deg"));
            }
            const int hourGap = qAbs(when.time().hour() - 13);
            if (hourGap < bucket.bestHour) {
                bucket.bestHour = hourGap;
                bucket.icon = item.value(QStringLiteral("weather")).toArray().at(0).toObject()
                                  .value(QStringLiteral("icon")).toString();
            }
        }
        // Сегодня уже в блоке текущей погоды — в колонках только следующие дни.
        const QDate today = QDate::currentDate();
        for (const Bucket &bucket : buckets) {
            if (bucket.date <= today)
                continue;
            QVariantMap day;
            day.insert(QStringLiteral("label"), locale.toString(bucket.date, QStringLiteral("ddd")));
            day.insert(QStringLiteral("icon"), bucket.icon);
            day.insert(QStringLiteral("minText"), QString::number(qRound(bucket.tmin)) + QStringLiteral("°"));
            day.insert(QStringLiteral("maxText"), QString::number(qRound(bucket.tmax)) + QStringLiteral("°"));
            day.insert(QStringLiteral("windText"), windLine(qRound(bucket.wind), 0, bucket.windDeg));
            days.push_back(day);
            if (days.size() >= 4)
                break;
        }
    }
    emit ready(current, days, {});
}

void WeatherClient::fetchOpenMeteo(int generation)
{
    const double lat = m_city.value(QStringLiteral("lat")).toDouble();
    const double lon = m_city.value(QStringLiteral("lon")).toDouble();
    if (qAbs(lat) < 0.0001 && qAbs(lon) < 0.0001) {
        emit ready({}, {}, QStringLiteral("для Open-Meteo нужны координаты"));
        return;
    }
    QUrl url(QStringLiteral("https://api.open-meteo.com/v1/forecast"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("latitude"), QString::number(lat, 'f', 6));
    query.addQueryItem(QStringLiteral("longitude"), QString::number(lon, 'f', 6));
    query.addQueryItem(QStringLiteral("current"),
                       QStringLiteral("temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,wind_direction_10m,is_day"));
    query.addQueryItem(QStringLiteral("daily"),
                       QStringLiteral("weather_code,temperature_2m_max,temperature_2m_min,wind_speed_10m_max,wind_direction_10m_dominant"));
    query.addQueryItem(QStringLiteral("timezone"), QStringLiteral("auto"));
    query.addQueryItem(QStringLiteral("forecast_days"), QStringLiteral("5"));
    query.addQueryItem(QStringLiteral("wind_speed_unit"), QStringLiteral("ms"));
    url.setQuery(query);
    get(url, [this, generation](QByteArray body, QString error) {
        if (generation != m_generation)
            return;
        gotOpenMeteo(body, error);
    });
}

void WeatherClient::gotOpenMeteo(const QByteArray &body, const QString &error)
{
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    if (!error.isEmpty() || root.value(QStringLiteral("error")).toBool() || root.value(QStringLiteral("current")).toObject().isEmpty()) {
        QString message = error;
        if (message.isEmpty())
            message = root.value(QStringLiteral("reason")).toString();
        emit ready({}, {}, message.isEmpty() ? QStringLiteral("погода недоступна") : message.left(120));
        return;
    }

    const QJsonObject currentObject = root.value(QStringLiteral("current")).toObject();
    const int code = currentObject.value(QStringLiteral("weather_code")).toInt();
    const bool day = currentObject.value(QStringLiteral("is_day")).toInt(1) != 0;
    const double temp = currentObject.value(QStringLiteral("temperature_2m")).toDouble();
    const double feels = currentObject.value(QStringLiteral("apparent_temperature")).toDouble();
    const double wind = currentObject.value(QStringLiteral("wind_speed_10m")).toDouble();

    QVariantMap current;
    current.insert(QStringLiteral("description"), wmoText(code));
    current.insert(QStringLiteral("icon"), wmoIcon(code, day));
    current.insert(QStringLiteral("tempText"), QString::number(temp, 'f', 1) + QStringLiteral("°"));
    current.insert(QStringLiteral("feelsText"), QString::number(feels, 'f', 0) + QStringLiteral("°"));
    current.insert(QStringLiteral("humidity"), currentObject.value(QStringLiteral("relative_humidity_2m")).toInt());
    current.insert(QStringLiteral("windText"),
                   windLine(wind, 1, currentObject.value(QStringLiteral("wind_direction_10m"))));
    current.insert(QStringLiteral("lat"), m_city.value(QStringLiteral("lat")));
    current.insert(QStringLiteral("lon"), m_city.value(QStringLiteral("lon")));

    const QJsonObject daily = root.value(QStringLiteral("daily")).toObject();
    const QJsonArray times = daily.value(QStringLiteral("time")).toArray();
    const QJsonArray codes = daily.value(QStringLiteral("weather_code")).toArray();
    const QJsonArray mins = daily.value(QStringLiteral("temperature_2m_min")).toArray();
    const QJsonArray maxs = daily.value(QStringLiteral("temperature_2m_max")).toArray();
    const QJsonArray winds = daily.value(QStringLiteral("wind_speed_10m_max")).toArray();
    const QJsonArray windDirs = daily.value(QStringLiteral("wind_direction_10m_dominant")).toArray();
    const QLocale locale(QLocale::Russian, QLocale::Russia);
    const QDate today = QDate::currentDate();
    QVariantList days;
    const int count = qMin(times.size(), qMin(codes.size(), qMin(mins.size(), qMin(maxs.size(), winds.size()))));
    for (int i = 0; i < count; ++i) {
        const QDate date = QDate::fromString(times.at(i).toString(), Qt::ISODate);
        // Сегодня уже в блоке текущей погоды — в колонках только следующие дни.
        if (!date.isValid() || date <= today)
            continue;
        QVariantMap dayMap;
        dayMap.insert(QStringLiteral("label"), locale.toString(date, QStringLiteral("ddd")));
        dayMap.insert(QStringLiteral("icon"), wmoIcon(codes.at(i).toInt(), true));
        dayMap.insert(QStringLiteral("minText"), QString::number(qRound(mins.at(i).toDouble())) + QStringLiteral("°"));
        dayMap.insert(QStringLiteral("maxText"), QString::number(qRound(maxs.at(i).toDouble())) + QStringLiteral("°"));
        const QJsonValue dir = i < windDirs.size() ? windDirs.at(i) : QJsonValue();
        dayMap.insert(QStringLiteral("windText"), windLine(qRound(winds.at(i).toDouble()), 0, dir));
        days.push_back(dayMap);
        if (days.size() >= 4)
            break;
    }
    emit ready(current, days, {});
}

void WeatherClient::searchOpenMeteo(const QString &query)
{
    const QString text = query.trimmed();
    if (text.isEmpty()) {
        emit searchReady({}, QStringLiteral("введите название"));
        return;
    }
    bool numeric = false;
    text.toInt(&numeric);
    if (numeric) {
        emit searchReady({}, QStringLiteral("для Open-Meteo введите название города"));
        return;
    }
    QUrl url(QStringLiteral("https://geocoding-api.open-meteo.com/v1/search"));
    QUrlQuery queryItems;
    queryItems.addQueryItem(QStringLiteral("name"), text);
    queryItems.addQueryItem(QStringLiteral("count"), QStringLiteral("5"));
    queryItems.addQueryItem(QStringLiteral("language"), QStringLiteral("ru"));
    queryItems.addQueryItem(QStringLiteral("format"), QStringLiteral("json"));
    url.setQuery(queryItems);
    get(url, [this](QByteArray body, QString error) {
        if (!error.isEmpty()) {
            emit searchReady({}, error);
            return;
        }
        const QJsonObject root = QJsonDocument::fromJson(body).object();
        if (root.value(QStringLiteral("error")).toBool()) {
            const QString reason = root.value(QStringLiteral("reason")).toString();
            emit searchReady({}, reason.isEmpty() ? QStringLiteral("поиск недоступен") : reason.left(120));
            return;
        }
        QVariantList results;
        const QJsonArray list = root.value(QStringLiteral("results")).toArray();
        for (const QJsonValue &value : list) {
            const QJsonObject object = value.toObject();
            const QString name = object.value(QStringLiteral("name")).toString();
            QVariantMap city;
            city.insert(QStringLiteral("name"), name);
            city.insert(QStringLiteral("local_name"), name);
            city.insert(QStringLiteral("country"), object.value(QStringLiteral("country_code")).toString());
            city.insert(QStringLiteral("state"), object.value(QStringLiteral("admin1")).toString());
            city.insert(QStringLiteral("lat"), object.value(QStringLiteral("latitude")).toDouble());
            city.insert(QStringLiteral("lon"), object.value(QStringLiteral("longitude")).toDouble());
            city.insert(QStringLiteral("id"), 0);
            results.push_back(city);
        }
        if (results.isEmpty())
            emit searchReady({}, QStringLiteral("ничего не найдено"));
        else
            emit searchReady(results, {});
    });
}

void WeatherClient::search(const QString &query)
{
    if (m_source != QLatin1String("openweather")) {
        searchOpenMeteo(query);
        return;
    }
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
