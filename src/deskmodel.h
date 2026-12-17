#pragma once

#include "configstore.h"
#include "mailclient.h"
#include "statsampler.h"
#include "weatherclient.h"

#include <QObject>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>

class DeskModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString kernel READ kernel NOTIFY statsChanged)
    Q_PROPERTY(QString uptime READ uptime NOTIFY statsChanged)
    Q_PROPERTY(QString loadavg READ loadavg NOTIFY statsChanged)
    Q_PROPERTY(QVariantMap memory READ memory NOTIFY statsChanged)
    Q_PROPERTY(QVariantList cores READ cores NOTIFY statsChanged)
    Q_PROPERTY(QString fan READ fan NOTIFY statsChanged)
    Q_PROPERTY(QVariantList topCpu READ topCpu NOTIFY statsChanged)
    Q_PROPERTY(QVariantList topMem READ topMem NOTIFY statsChanged)
    Q_PROPERTY(QVariantMap diskio READ diskio NOTIFY statsChanged)
    Q_PROPERTY(QVariantList partitions READ partitions NOTIFY statsChanged)
    Q_PROPERTY(QVariantMap swapMem READ swapMem NOTIFY statsChanged)
    Q_PROPERTY(QVariantMap battery READ battery NOTIFY statsChanged)
    Q_PROPERTY(QVariantMap network READ network NOTIFY statsChanged)
    Q_PROPERTY(QVariantList connections READ connections NOTIFY statsChanged)
    Q_PROPERTY(int inbound READ inbound NOTIFY statsChanged)
    Q_PROPERTY(int outbound READ outbound NOTIFY statsChanged)
    Q_PROPERTY(QString music READ music NOTIFY statsChanged)
    Q_PROPERTY(QString publicIp READ publicIp NOTIFY publicIpChanged)
    Q_PROPERTY(QVariantMap weather READ weather NOTIFY weatherChanged)
    Q_PROPERTY(QVariantList forecast READ forecast NOTIFY weatherChanged)
    Q_PROPERTY(QString weatherNote READ weatherNote NOTIFY weatherChanged)
    Q_PROPERTY(bool mailConfigured READ mailConfigured NOTIFY mailChanged)
    Q_PROPERTY(QVariantList mail READ mail NOTIFY mailChanged)
    Q_PROPERTY(int calYear READ calYear NOTIFY calendarChanged)
    Q_PROPERTY(int calMonth READ calMonth NOTIFY calendarChanged)
    Q_PROPERTY(int calDay READ calDay NOTIFY calendarChanged)
    Q_PROPERTY(QString cityLabel READ cityLabel NOTIFY configChanged)
    Q_PROPERTY(double cityLat READ cityLat NOTIFY configChanged)
    Q_PROPERTY(double cityLon READ cityLon NOTIFY configChanged)
    Q_PROPERTY(bool hasApiKey READ hasApiKey NOTIFY configChanged)
    Q_PROPERTY(bool apiKeyFromEnv READ apiKeyFromEnv NOTIFY configChanged)
    Q_PROPERTY(QString weatherSource READ weatherSource NOTIFY configChanged)
    Q_PROPERTY(bool widgetEnabled READ widgetEnabled NOTIFY configChanged)
    Q_PROPERTY(QVariantList mailEditor READ mailEditor NOTIFY configChanged)
    Q_PROPERTY(QVariantList cityResults READ cityResults NOTIFY searchChanged)
    Q_PROPERTY(QString searchNote READ searchNote NOTIFY searchChanged)
    Q_PROPERTY(QString platformNote READ platformNote CONSTANT)

public:
    explicit DeskModel(const QString &platformNote, QObject *parent = nullptr);
    ~DeskModel() override;

    QString kernel() const { return m_kernel; }
    QString uptime() const { return m_uptime; }
    QString loadavg() const { return m_loadavg; }
    QVariantMap memory() const { return m_memory; }
    QVariantList cores() const { return m_cores; }
    QString fan() const { return m_fan; }
    QVariantList topCpu() const { return m_topCpu; }
    QVariantList topMem() const { return m_topMem; }
    QVariantMap diskio() const { return m_diskio; }
    QVariantList partitions() const { return m_partitions; }
    QVariantMap swapMem() const { return m_swap; }
    QVariantMap battery() const { return m_battery; }
    QVariantMap network() const { return m_network; }
    QVariantList connections() const { return m_connections; }
    int inbound() const { return m_inbound; }
    int outbound() const { return m_outbound; }
    QString music() const { return m_music; }
    QString publicIp() const { return m_publicIp; }
    QVariantMap weather() const { return m_weather; }
    QVariantList forecast() const { return m_forecast; }
    QString weatherNote() const { return m_weatherNote; }
    bool mailConfigured() const { return m_mailConfigured; }
    QVariantList mail() const { return m_mail; }
    int calYear() const { return m_calYear; }
    int calMonth() const { return m_calMonth; }
    int calDay() const { return m_calDay; }
    QString cityLabel() const;
    double cityLat() const;
    double cityLon() const;
    bool hasApiKey() const;
    bool apiKeyFromEnv() const;
    QString weatherSource() const;
    bool widgetEnabled() const;
    QVariantList mailEditor() const;
    QVariantList cityResults() const { return m_cityResults; }
    QString searchNote() const { return m_searchNote; }
    QString platformNote() const { return m_platformNote; }

    Q_INVOKABLE void searchCity(const QString &query);
    Q_INVOKABLE void chooseCity(const QVariantMap &city);
    Q_INVOKABLE void chooseCityId(int id);
    Q_INVOKABLE void chooseCoordinates(double lat, double lon, const QString &label);
    Q_INVOKABLE void setWeatherSource(const QString &source);
    Q_INVOKABLE void setWidgetEnabled(bool enabled);
    Q_INVOKABLE void saveApiKey(const QString &key);
    Q_INVOKABLE void saveMailEditor(const QVariantList &rows);
    Q_INVOKABLE void refreshWeather();
    Q_INVOKABLE void refreshMail();
    Q_INVOKABLE QString statusLine() const;

signals:
    void statsChanged();
    void weatherChanged();
    void mailChanged();
    void calendarChanged();
    void publicIpChanged();
    void configChanged();
    void widgetEnabledChanged();
    void searchChanged();
    void settingsRequested();
    void warmupFinished();

private:
    void applyStats(const QVariantMap &stats);
    void tickClock();
    void fetchPublicIp();
    void pushOverrides();
    void bindWeatherClient();
    void noteWarmup();

    ConfigStore m_config;
    WeatherClient m_weatherClient;
    MailClient m_mailClient;
    StatSampler *m_sampler = nullptr;
    QThread m_thread;

    QString m_kernel;
    QString m_uptime;
    QString m_loadavg;
    QVariantMap m_memory;
    QVariantList m_cores;
    QString m_fan;
    QVariantList m_topCpu;
    QVariantList m_topMem;
    QVariantMap m_diskio;
    QVariantList m_partitions;
    QVariantMap m_swap;
    QVariantMap m_battery;
    QVariantMap m_network;
    QVariantList m_connections;
    int m_inbound = 0;
    int m_outbound = 0;
    QString m_music;
    QString m_publicIp = QStringLiteral("…");
    QVariantMap m_weather;
    QVariantList m_forecast;
    QString m_weatherNote;
    bool m_mailConfigured = false;
    QVariantList m_mail;
    int m_calYear = 0;
    int m_calMonth = 0;
    int m_calDay = 0;
    QVariantList m_cityResults;
    QString m_searchNote;
    QString m_platformNote;
    bool m_blockCityFetch = false;
    bool m_gotStats = false;
    bool m_gotWeather = false;
    bool m_gotMail = false;
    bool m_warm = false;
    int m_ipAttempt = 0;
    class QNetworkAccessManager *m_net = nullptr;
};
