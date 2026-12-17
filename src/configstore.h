#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class ConfigStore : public QObject
{
    Q_OBJECT
public:
    explicit ConfigStore(QObject *parent = nullptr);

    QString path() const;
    QString apiKey() const;
    bool apiKeyFromEnv() const;
    bool hasApiKey() const;
    QVariantMap city() const;
    QVariantList mailAccounts() const;
    QString interfaceOverride() const;
    QString diskOverride() const;
    QString weatherSource() const;
    bool widgetEnabled() const;

    void setApiKey(const QString &key);
    void setCity(const QVariantMap &city);
    void setWeatherSource(const QString &source);
    void setWidgetEnabled(bool enabled);
    void setMailAccounts(const QVariantList &accounts);

signals:
    void changed();

private:
    void load();
    void seedFromLegacy();
    void save();
    bool legacyAssigns(const QString &path, QVariantMap *values) const;
    QVariantMap legacyMail(const QString &path, const QString &fallbackName) const;

    QString m_path;
    QVariantMap m_root;
};
