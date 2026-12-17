#include "deskmodel.h"

#include <QtNumeric>
#include <QDate>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QUrl>

DeskModel::DeskModel(const QString &platformNote, QObject *parent)
    : QObject(parent)
    , m_platformNote(platformNote)
    , m_net(new QNetworkAccessManager(this))
{
    m_sampler = new StatSampler;
    m_sampler->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_sampler, &QObject::deleteLater);
    connect(m_sampler, &StatSampler::sampled, this, &DeskModel::applyStats);
    connect(&m_thread, &QThread::started, m_sampler, &StatSampler::start);

    connect(&m_config, &ConfigStore::changed, this, [this] {
        emit configChanged();
        if (m_blockCityFetch)
            return;
        pushOverrides();
        bindWeatherClient();
        m_mailClient.setAccounts(m_config.mailAccounts());
        refreshWeather();
        refreshMail();
    });
    connect(&m_weatherClient, &WeatherClient::ready, this,
            [this](const QVariantMap &current, const QVariantList &forecast, const QString &error) {
                m_weather = current;
                m_forecast = forecast;
                m_weatherNote = error;
                emit weatherChanged();
                m_gotWeather = true;
                noteWarmup();
            });
    connect(&m_weatherClient, &WeatherClient::cityResolved, this, [this](const QVariantMap &city) {
        const QVariantMap current = m_config.city();
        const bool same = current.value(QStringLiteral("id")).toInt() == city.value(QStringLiteral("id")).toInt()
            && current.value(QStringLiteral("local_name")).toString() == city.value(QStringLiteral("local_name")).toString()
            && qAbs(current.value(QStringLiteral("lat")).toDouble() - city.value(QStringLiteral("lat")).toDouble()) < 0.0001
            && qAbs(current.value(QStringLiteral("lon")).toDouble() - city.value(QStringLiteral("lon")).toDouble()) < 0.0001;
        if (same)
            return;
        m_blockCityFetch = true;
        m_config.setCity(city);
        m_blockCityFetch = false;
        emit configChanged();
    });
    connect(&m_weatherClient, &WeatherClient::searchReady, this,
            [this](const QVariantList &results, const QString &error) {
                m_cityResults = results;
                m_searchNote = error;
                emit searchChanged();
            });
    connect(&m_mailClient, &MailClient::ready, this, [this](const QVariantList &rows, bool configured) {
        m_mail = rows;
        m_mailConfigured = configured;
        emit mailChanged();
        m_gotMail = true;
        noteWarmup();
    });

    tickClock();
    auto *clock = new QTimer(this);
    connect(clock, &QTimer::timeout, this, &DeskModel::tickClock);
    clock->start(1000);

    auto *weatherTimer = new QTimer(this);
    connect(weatherTimer, &QTimer::timeout, this, &DeskModel::refreshWeather);
    weatherTimer->start(10 * 60 * 1000);
    auto *mailTimer = new QTimer(this);
    connect(mailTimer, &QTimer::timeout, this, &DeskModel::refreshMail);
    mailTimer->start(5 * 60 * 1000);
    auto *ipTimer = new QTimer(this);
    connect(ipTimer, &QTimer::timeout, this, &DeskModel::fetchPublicIp);
    ipTimer->start(30 * 60 * 1000);

    pushOverrides();
    bindWeatherClient();
    m_mailClient.setAccounts(m_config.mailAccounts());
    m_thread.start();
    refreshWeather();
    refreshMail();
    fetchPublicIp();
}

DeskModel::~DeskModel()
{
    m_thread.quit();
    m_thread.wait(2000);
}

double DeskModel::cityLat() const
{
    return m_config.city().value(QStringLiteral("lat")).toDouble();
}

double DeskModel::cityLon() const
{
    return m_config.city().value(QStringLiteral("lon")).toDouble();
}

QString DeskModel::cityLabel() const
{
    const QVariantMap city = m_config.city();
    const QString local = city.value(QStringLiteral("local_name")).toString();
    if (!local.isEmpty())
        return local;
    const QString name = city.value(QStringLiteral("name")).toString();
    if (!name.isEmpty())
        return name;
    const int id = city.value(QStringLiteral("id")).toInt();
    if (id > 0)
        return QStringLiteral("id ") + QString::number(id);
    return QStringLiteral("нет настройки");
}

bool DeskModel::hasApiKey() const
{
    return m_config.hasApiKey();
}

bool DeskModel::apiKeyFromEnv() const
{
    return m_config.apiKeyFromEnv();
}

QString DeskModel::weatherSource() const
{
    return m_config.weatherSource();
}

bool DeskModel::widgetEnabled() const
{
    return m_config.widgetEnabled();
}

void DeskModel::setWidgetEnabled(bool enabled)
{
    if (m_config.widgetEnabled() == enabled)
        return;
    m_config.setWidgetEnabled(enabled);
    emit widgetEnabledChanged();
}

void DeskModel::bindWeatherClient()
{
    m_weatherClient.setApiKey(m_config.apiKey());
    m_weatherClient.setSource(m_config.weatherSource());
}

void DeskModel::setWeatherSource(const QString &source)
{
    m_config.setWeatherSource(source);
}

QVariantList DeskModel::mailEditor() const
{
    QVariantList rows;
    for (const QVariant &item : m_config.mailAccounts()) {
        const QVariantMap account = item.toMap();
        rows.push_back(QVariantMap{
            {QStringLiteral("name"), account.value(QStringLiteral("name")).toString()},
            {QStringLiteral("host"), account.value(QStringLiteral("host")).toString()},
            {QStringLiteral("port"), account.value(QStringLiteral("port")).toInt()},
            {QStringLiteral("user"), account.value(QStringLiteral("user")).toString()},
            {QStringLiteral("hasPassword"), !account.value(QStringLiteral("password")).toString().isEmpty()},
        });
    }
    return rows;
}

void DeskModel::searchCity(const QString &query)
{
    m_searchNote = QStringLiteral("поиск…");
    emit searchChanged();
    bindWeatherClient();
    m_weatherClient.search(query);
}

void DeskModel::chooseCity(const QVariantMap &city)
{
    m_config.setCity(city);
    m_searchNote = QStringLiteral("сохранено");
    emit searchChanged();
}

void DeskModel::chooseCoordinates(double lat, double lon, const QString &label)
{
    const bool bad = !qIsFinite(lat) || !qIsFinite(lon) || lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0
        || (qAbs(lat) < 0.000001 && qAbs(lon) < 0.000001);
    if (bad) {
        m_searchNote = QStringLiteral("нужны широта и долгота");
        emit searchChanged();
        return;
    }
    const QString name = label.trimmed().isEmpty()
        ? QString::number(lat, 'f', 6) + QStringLiteral(", ") + QString::number(lon, 'f', 6)
        : label.trimmed();
    QVariantMap city;
    city.insert(QStringLiteral("lat"), lat);
    city.insert(QStringLiteral("lon"), lon);
    city.insert(QStringLiteral("local_name"), name);
    city.insert(QStringLiteral("name"), name);
    city.insert(QStringLiteral("id"), 0);
    m_config.setCity(city);
    m_searchNote = QStringLiteral("координаты сохранены");
    emit searchChanged();
}

void DeskModel::chooseCityId(int id)
{
    if (id <= 0)
        return;
    QVariantMap city;
    city.insert(QStringLiteral("id"), id);
    m_config.setCity(city);
}

void DeskModel::saveApiKey(const QString &key)
{
    if (key.trimmed().isEmpty())
        return;
    m_config.setApiKey(key.trimmed());
}

void DeskModel::saveMailEditor(const QVariantList &rows)
{
    const QVariantList previous = m_config.mailAccounts();
    QVariantList merged;
    for (int i = 0; i < rows.size(); ++i) {
        QVariantMap row = rows.at(i).toMap();
        const QString user = row.value(QStringLiteral("user")).toString().trimmed();
        const QString host = row.value(QStringLiteral("host")).toString().trimmed();
        if (user.isEmpty() || host.isEmpty())
            continue;
        QString password = row.value(QStringLiteral("password")).toString();
        if (password.isEmpty()) {
            for (const QVariant &old : previous) {
                const QVariantMap account = old.toMap();
                if (account.value(QStringLiteral("user")).toString() == user
                    && account.value(QStringLiteral("host")).toString() == host) {
                    password = account.value(QStringLiteral("password")).toString();
                    if (row.value(QStringLiteral("script")).toString().isEmpty())
                        row.insert(QStringLiteral("script"), account.value(QStringLiteral("script")));
                    break;
                }
            }
        }
        if (password.isEmpty())
            continue;
        int port = row.value(QStringLiteral("port")).toInt();
        if (port <= 0)
            port = 993;
        QString name = row.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            if (host.contains(QStringLiteral("gmail"), Qt::CaseInsensitive))
                name = QStringLiteral("Gmail");
            else if (host.contains(QStringLiteral("yandex"), Qt::CaseInsensitive))
                name = QStringLiteral("Yandex");
            else
                name = host;
        }
        row.insert(QStringLiteral("name"), name);
        row.insert(QStringLiteral("host"), host);
        row.insert(QStringLiteral("user"), user);
        row.insert(QStringLiteral("password"), password);
        row.insert(QStringLiteral("port"), port);
        row.remove(QStringLiteral("hasPassword"));
        merged.push_back(row);
    }
    m_config.setMailAccounts(merged);
}

void DeskModel::refreshWeather()
{
    bindWeatherClient();
    m_weatherClient.fetch(m_config.city());
}

void DeskModel::refreshMail()
{
    m_mailClient.setAccounts(m_config.mailAccounts());
    m_mailClient.refresh();
}

QString DeskModel::statusLine() const
{
    QStringList mailBits;
    for (const QVariant &item : m_mail) {
        const QVariantMap row = item.toMap();
        mailBits << row.value(QStringLiteral("name")).toString() + QLatin1Char('=')
                        + row.value(QStringLiteral("countText")).toString();
    }
    const QString weather = m_weatherNote.isEmpty()
        ? cityLabel() + QLatin1Char(' ') + m_weather.value(QStringLiteral("description")).toString()
              + QLatin1Char(' ') + m_weather.value(QStringLiteral("tempText")).toString()
        : m_weatherNote;
    return QStringLiteral("погода: %1\nпрогноз: %2\nпочта: %3\nядро: %4\nпубличный ip: %5")
        .arg(weather)
        .arg(m_forecast.size())
        .arg(m_mailConfigured ? mailBits.join(QStringLiteral(", ")) : QStringLiteral("нет настройки"))
        .arg(m_kernel)
        .arg(m_publicIp);
}

void DeskModel::applyStats(const QVariantMap &stats)
{
    m_kernel = stats.value(QStringLiteral("kernel")).toString();
    m_uptime = stats.value(QStringLiteral("uptime")).toString();
    m_loadavg = stats.value(QStringLiteral("loadavg")).toString();
    m_memory = stats.value(QStringLiteral("memory")).toMap();
    m_cores = stats.value(QStringLiteral("cores")).toList();
    m_fan = stats.value(QStringLiteral("fan")).toString();
    m_topCpu = stats.value(QStringLiteral("topCpu")).toList();
    m_topMem = stats.value(QStringLiteral("topMem")).toList();
    m_diskio = stats.value(QStringLiteral("diskio")).toMap();
    m_partitions = stats.value(QStringLiteral("partitions")).toList();
    m_swap = stats.value(QStringLiteral("swap")).toMap();
    m_battery = stats.value(QStringLiteral("battery")).toMap();
    m_network = stats.value(QStringLiteral("network")).toMap();
    m_connections = stats.value(QStringLiteral("connections")).toList();
    m_inbound = stats.value(QStringLiteral("inbound")).toInt();
    m_outbound = stats.value(QStringLiteral("outbound")).toInt();
    m_music = stats.value(QStringLiteral("music")).toString();
    emit statsChanged();
    m_gotStats = true;
    noteWarmup();
}

void DeskModel::tickClock()
{
    const QDate today = QDate::currentDate();
    if (m_calYear == today.year() && m_calMonth == today.month() && m_calDay == today.day())
        return;
    m_calYear = today.year();
    m_calMonth = today.month();
    m_calDay = today.day();
    emit calendarChanged();
}

void DeskModel::fetchPublicIp()
{
    const QUrl url = m_ipAttempt == 0 ? QUrl(QStringLiteral("https://api.ipify.org"))
                                      : QUrl(QStringLiteral("https://icanhazip.com"));
    QNetworkRequest request(url);
    request.setTransferTimeout(8000);
    QNetworkReply *reply = m_net->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const QString body = QString::fromUtf8(reply->readAll()).trimmed();
        const bool looksIp = body.contains(QLatin1Char('.')) || body.contains(QLatin1Char(':'));
        if (reply->error() == QNetworkReply::NoError && looksIp && body.size() < 80) {
            m_publicIp = body;
            m_ipAttempt = 0;
            emit publicIpChanged();
            return;
        }
        if (m_ipAttempt == 0) {
            m_ipAttempt = 1;
            fetchPublicIp();
            return;
        }
        m_ipAttempt = 0;
        if (m_publicIp.isEmpty() || m_publicIp == QStringLiteral("…")) {
            m_publicIp = QStringLiteral("—");
            emit publicIpChanged();
        }
    });
}

void DeskModel::pushOverrides()
{
    QMetaObject::invokeMethod(m_sampler, "setOverrides", Qt::QueuedConnection,
                              Q_ARG(QString, m_config.interfaceOverride()),
                              Q_ARG(QString, m_config.diskOverride()));
}

void DeskModel::noteWarmup()
{
    if (m_warm || !m_gotStats || !m_gotWeather || !m_gotMail)
        return;
    m_warm = true;
    emit warmupFinished();
}
