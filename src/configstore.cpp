#include "configstore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>

namespace {

QStringList legacyPaths(const QString &fileName)
{
    const QString home = QDir::homePath();
    return {
        home + QStringLiteral("/.scripts/") + fileName,
        home + QStringLiteral("/rtserv_XZ/scripts/.scripts/") + fileName,
        home + QStringLiteral("/qt_conky/conky/.conky/myconky1/.scripts/") + fileName,
    };
}

QString firstExisting(const QStringList &paths)
{
    for (const QString &path : paths) {
        if (QFileInfo::exists(path))
            return path;
    }
    return {};
}

} // namespace

ConfigStore::ConfigStore(QObject *parent)
    : QObject(parent)
    , m_path(QDir::homePath() + QStringLiteral("/.config/qt_conky/config.json"))
{
    load();
    seedFromLegacy();
}

QString ConfigStore::path() const
{
    return m_path;
}

QString ConfigStore::apiKey() const
{
    const QByteArray env = qgetenv("OPENWEATHER_API_KEY").trimmed();
    if (!env.isEmpty())
        return QString::fromUtf8(env);
    return m_root.value(QStringLiteral("openweather_api_key")).toString().trimmed();
}

bool ConfigStore::apiKeyFromEnv() const
{
    return !qgetenv("OPENWEATHER_API_KEY").trimmed().isEmpty();
}

bool ConfigStore::hasApiKey() const
{
    return !apiKey().isEmpty();
}

QVariantMap ConfigStore::city() const
{
    return m_root.value(QStringLiteral("city")).toMap();
}

QVariantList ConfigStore::mailAccounts() const
{
    return m_root.value(QStringLiteral("mail")).toList();
}

QString ConfigStore::interfaceOverride() const
{
    return m_root.value(QStringLiteral("interface")).toString().trimmed();
}

QString ConfigStore::diskOverride() const
{
    return m_root.value(QStringLiteral("disk")).toString().trimmed();
}

QString ConfigStore::weatherSource() const
{
    const QString value = m_root.value(QStringLiteral("weather_source")).toString().trimmed();
    if (value == QLatin1String("openweather"))
        return QStringLiteral("openweather");
    return QStringLiteral("open-meteo");
}

bool ConfigStore::widgetEnabled() const
{
    if (!m_root.contains(QStringLiteral("widget_enabled")))
        return true;
    return m_root.value(QStringLiteral("widget_enabled")).toBool();
}

void ConfigStore::setApiKey(const QString &key)
{
    m_root.insert(QStringLiteral("openweather_api_key"), key.trimmed());
    save();
    emit changed();
}

void ConfigStore::setCity(const QVariantMap &city)
{
    m_root.insert(QStringLiteral("city"), city);
    save();
    emit changed();
}

void ConfigStore::setWidgetEnabled(bool enabled)
{
    if (m_root.contains(QStringLiteral("widget_enabled"))
        && m_root.value(QStringLiteral("widget_enabled")).toBool() == enabled)
        return;
    m_root.insert(QStringLiteral("widget_enabled"), enabled);
    save();
    emit changed();
}

void ConfigStore::setWeatherSource(const QString &source)
{
    const QString normalized = source == QLatin1String("openweather")
        ? QStringLiteral("openweather")
        : QStringLiteral("open-meteo");
    if (m_root.value(QStringLiteral("weather_source")).toString() == normalized)
        return;
    m_root.insert(QStringLiteral("weather_source"), normalized);
    save();
    emit changed();
}

void ConfigStore::setMailAccounts(const QVariantList &accounts)
{
    m_root.insert(QStringLiteral("mail"), accounts);
    save();
    emit changed();
}

void ConfigStore::load()
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (doc.isObject())
        m_root = doc.object().toVariantMap();
}

bool ConfigStore::legacyAssigns(const QString &path, QVariantMap *values) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QString text = QString::fromUtf8(file.readAll());
    static const QRegularExpression lineRe(
        QStringLiteral("^\\s*([A-Za-z_][A-Za-z0-9_]*)\\s*=\\s*(.+)\\s*$"));
    bool any = false;
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        const QRegularExpressionMatch match = lineRe.match(line);
        if (!match.hasMatch())
            continue;
        QString raw = match.captured(2).trimmed();
        if (raw.endsWith(QLatin1Char(',')))
            raw.chop(1);
        raw = raw.trimmed();
        QString value = raw;
        if (raw.size() >= 2) {
            const QChar quote = raw.front();
            if ((quote == QLatin1Char('"') || quote == QLatin1Char('\'')) && raw.back() == quote)
                value = raw.mid(1, raw.size() - 2);
        }
        values->insert(match.captured(1).toLower(), value);
        any = true;
    }
    return any;
}

QVariantMap ConfigStore::legacyMail(const QString &path, const QString &fallbackName) const
{
    QVariantMap values;
    if (!legacyAssigns(path, &values))
        return {};
    QString host = values.value(QStringLiteral("server")).toString().trimmed();
    const QString user = values.value(QStringLiteral("username")).toString().trimmed();
    QString pass = values.value(QStringLiteral("password")).toString();
    if (pass.isEmpty())
        pass = values.value(QStringLiteral("passwd")).toString();
    if (host.isEmpty() || user.isEmpty() || pass.isEmpty())
        return {};
    int port = values.value(QStringLiteral("port")).toString().toInt();
    if (port <= 0)
        port = 993;
    QString name = fallbackName;
    if (host.contains(QStringLiteral("gmail"), Qt::CaseInsensitive))
        name = QStringLiteral("Gmail");
    else if (host.contains(QStringLiteral("yandex"), Qt::CaseInsensitive)
             || host.contains(QStringLiteral("ya.ru"), Qt::CaseInsensitive))
        name = QStringLiteral("Yandex");
    if (host == QLatin1String("imap.yandex.ru") || host == QLatin1String("imap.yandex.com"))
        host = QStringLiteral("imap.yandex.kz");
    return {
        {QStringLiteral("name"), name},
        {QStringLiteral("host"), host},
        {QStringLiteral("port"), port},
        {QStringLiteral("user"), user},
        {QStringLiteral("password"), pass},
        {QStringLiteral("script"), path},
    };
}

void ConfigStore::seedFromLegacy()
{
    bool dirty = false;
    if (m_root.value(QStringLiteral("openweather_api_key")).toString().trimmed().isEmpty()) {
        const QString meteo = firstExisting(legacyPaths(QStringLiteral("meteo.py")));
        QVariantMap values;
        if (!meteo.isEmpty() && legacyAssigns(meteo, &values)) {
            const QString key = values.value(QStringLiteral("appid")).toString().trimmed();
            if (!key.isEmpty()) {
                m_root.insert(QStringLiteral("openweather_api_key"), key);
                dirty = true;
            }
            const QVariantMap city = m_root.value(QStringLiteral("city")).toMap();
            const bool hasCity = city.value(QStringLiteral("id")).toInt() > 0
                || (qAbs(city.value(QStringLiteral("lat")).toDouble()) > 0.0001
                    && qAbs(city.value(QStringLiteral("lon")).toDouble()) > 0.0001);
            if (!hasCity) {
                const int id = values.value(QStringLiteral("city_id")).toString().toInt();
                if (id > 0) {
                    m_root.insert(QStringLiteral("city"), QVariantMap{{QStringLiteral("id"), id}});
                    dirty = true;
                }
            }
        }
    } else {
        const QVariantMap city = m_root.value(QStringLiteral("city")).toMap();
        const bool hasCity = city.value(QStringLiteral("id")).toInt() > 0
            || qAbs(city.value(QStringLiteral("lat")).toDouble()) > 0.0001;
        if (!hasCity) {
            const QString meteo = firstExisting(legacyPaths(QStringLiteral("meteo.py")));
            QVariantMap values;
            if (!meteo.isEmpty() && legacyAssigns(meteo, &values)) {
                const int id = values.value(QStringLiteral("city_id")).toString().toInt();
                if (id > 0) {
                    m_root.insert(QStringLiteral("city"), QVariantMap{{QStringLiteral("id"), id}});
                    dirty = true;
                }
            }
        }
    }

    QVariantList mail = m_root.value(QStringLiteral("mail")).toList();
    bool usable = false;
    for (const QVariant &item : mail) {
        const QVariantMap row = item.toMap();
        if (!row.value(QStringLiteral("user")).toString().isEmpty()
            && !row.value(QStringLiteral("password")).toString().isEmpty()) {
            usable = true;
            break;
        }
    }
    if (!usable) {
        QVariantList seeded;
        const QString gmail = firstExisting(legacyPaths(QStringLiteral("gmail.py")));
        const QString yandex = firstExisting(legacyPaths(QStringLiteral("yandex.py")));
        const QVariantMap g = legacyMail(gmail, QStringLiteral("Gmail"));
        const QVariantMap y = legacyMail(yandex, QStringLiteral("Yandex"));
        if (!g.isEmpty())
            seeded.push_back(g);
        if (!y.isEmpty())
            seeded.push_back(y);
        if (!seeded.isEmpty()) {
            m_root.insert(QStringLiteral("mail"), seeded);
            dirty = true;
        }
    }

    if (dirty)
        save();
}

void ConfigStore::save()
{
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    file.write(QJsonDocument::fromVariant(m_root).toJson(QJsonDocument::Indented));
    file.commit();
    QFile::setPermissions(m_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
}
