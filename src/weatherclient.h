#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

class WeatherClient : public QObject
{
    Q_OBJECT
public:
    explicit WeatherClient(QObject *parent = nullptr);

    void setApiKey(const QString &key);
    void setSource(const QString &source);
    void fetch(const QVariantMap &city);
    void search(const QString &query);

signals:
    void ready(const QVariantMap &current, const QVariantList &forecast, const QString &error);
    void searchReady(const QVariantList &results, const QString &error);
    void cityResolved(const QVariantMap &city);

private:
    void get(const QUrl &url, const std::function<void(QByteArray, QString)> &done);
    QUrl weatherUrl(const QVariantMap &city) const;
    void gotCurrent(const QByteArray &body, const QString &error);
    void gotForecast(const QByteArray &body, const QString &error, const QVariantMap &current);
    void fetchOpenMeteo(int generation);
    void gotOpenMeteo(const QByteArray &body, const QString &error);
    void searchOpenMeteo(const QString &query);
    static QVariantMap cityFromGeo(const QJsonObject &object);

    QNetworkAccessManager m_net;
    QString m_key;
    QString m_source = QStringLiteral("open-meteo");
    QVariantMap m_city;
    int m_generation = 0;
};
