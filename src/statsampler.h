#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QVariantMap>

class StatSampler : public QObject
{
    Q_OBJECT
public:
    explicit StatSampler(QObject *parent = nullptr);

public slots:
    void start();
    void sample();
    void setOverrides(const QString &iface, const QString &disk);

signals:
    void sampled(const QVariantMap &stats);

private:
    struct CpuTick {
        quint64 busy = 0;
        quint64 total = 0;
    };
    struct Raw {
        QHash<int, CpuTick> cpu;
        QHash<QString, QPair<quint64, quint64>> diskSectors;
        QHash<QString, QPair<quint64, quint64>> netBytes;
    };

    Raw readRaw() const;
    QVariantMap build(const Raw &now, double dt);

    QString m_ifaceOverride;
    QString m_diskOverride;
    Raw m_prev;
    bool m_havePrev = false;
    QElapsedTimer m_clock;
    bool m_busy = false;
    QHash<int, QList<double>> m_cpuHist;
    QList<double> m_readHist;
    QList<double> m_writeHist;
    QList<double> m_downHist;
    QList<double> m_upHist;
};
