#include "mailclient.h"

#include <QFile>
#include <QFutureWatcher>
#include <QProcess>
#include <QSslSocket>
#include <QtConcurrent>

namespace {

QByteArray imapQuote(const QString &text)
{
    QString quoted;
    quoted.reserve(text.size() + 2);
    quoted += QLatin1Char('"');
    for (const QChar ch : text) {
        if (ch == QLatin1Char('\\') || ch == QLatin1Char('"'))
            quoted += QLatin1Char('\\');
        quoted += ch;
    }
    quoted += QLatin1Char('"');
    return quoted.toUtf8();
}

QStringList readTagged(QSslSocket &socket, const QByteArray &tag)
{
    QByteArray buffer;
    QStringList lines;
    const QByteArray prefix = tag + ' ';
    while (lines.size() < 200) {
        if (!buffer.contains('\n') && !socket.waitForReadyRead(10000))
            break;
        buffer += socket.readAll();
        int newline = -1;
        while ((newline = buffer.indexOf('\n')) >= 0) {
            QByteArray line = buffer.left(newline);
            buffer.remove(0, newline + 1);
            if (line.endsWith('\r'))
                line.chop(1);
            const QString text = QString::fromUtf8(line);
            lines.push_back(text);
            if (line.startsWith(prefix))
                return lines;
        }
    }
    return lines;
}

bool tagOk(const QStringList &lines, const QString &tag)
{
    const QString prefix = tag + QLatin1Char(' ');
    for (const QString &line : lines) {
        if (line.startsWith(prefix))
            return line.contains(QStringLiteral(" OK"));
    }
    return false;
}

int unseenFromSearch(const QStringList &lines)
{
    for (const QString &line : lines) {
        if (!line.startsWith(QLatin1String("* SEARCH")))
            continue;
        const QString rest = line.mid(8).trimmed();
        if (rest.isEmpty())
            return 0;
        return rest.split(QLatin1Char(' '), Qt::SkipEmptyParts).size();
    }
    return -1;
}

int imapUnseen(const QString &host, int port, const QString &user, const QString &password)
{
    if (!QSslSocket::supportsSsl())
        return -1;
    QSslSocket socket;
    socket.setPeerVerifyMode(QSslSocket::VerifyPeer);
    socket.connectToHostEncrypted(host, static_cast<quint16>(port));
    if (!socket.waitForEncrypted(10000))
        return -1;

    auto command = [&socket](const QByteArray &tag, const QByteArray &payload) {
        socket.write(tag + ' ' + payload + "\r\n");
        socket.flush();
        return readTagged(socket, tag);
    };

    // Greeting is an untagged "* OK ..." line.
    readTagged(socket, QByteArrayLiteral("*"));

    const QStringList login = command("a1", "LOGIN " + imapQuote(user) + " " + imapQuote(password));
    if (!tagOk(login, QStringLiteral("a1")))
        return -1;
    const QStringList examine = command("a2", "EXAMINE INBOX");
    if (!tagOk(examine, QStringLiteral("a2")))
        return -1;
    const QStringList search = command("a3", "SEARCH UNSEEN");
    const int count = unseenFromSearch(search);
    command("a4", "LOGOUT");
    socket.disconnectFromHost();
    return count;
}

int scriptCount(const QString &path, QString *shown)
{
    if (path.isEmpty() || !QFile::exists(path))
        return -1;
    for (const char *exe : {"python3", "python"}) {
        QProcess process;
        process.start(QString::fromLatin1(exe), {path});
        if (!process.waitForStarted(2000))
            continue;
        process.waitForFinished(20000);
        const QString output = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
        bool ok = false;
        const int value = output.toInt(&ok);
        if (ok && value >= 0)
            return value;
        if (!output.isEmpty() && shown)
            *shown = output.left(24);
    }
    return -1;
}

QVariantList checkAccounts(const QVariantList &accounts)
{
    QVariantList rows;
    for (const QVariant &item : accounts) {
        const QVariantMap account = item.toMap();
        const QString user = account.value(QStringLiteral("user")).toString();
        const QString password = account.value(QStringLiteral("password")).toString();
        QString host = account.value(QStringLiteral("host")).toString();
        if (host == QLatin1String("imap.yandex.ru") || host == QLatin1String("imap.yandex.com"))
            host = QStringLiteral("imap.yandex.kz");
        if (user.isEmpty() || password.isEmpty() || host.isEmpty())
            continue;
        int port = account.value(QStringLiteral("port")).toInt();
        if (port <= 0)
            port = 993;
        int count = imapUnseen(host, port, user, password);
        QString shown;
        if (count < 0)
            count = scriptCount(account.value(QStringLiteral("script")).toString(), &shown);
        QVariantMap row;
        row.insert(QStringLiteral("name"), account.value(QStringLiteral("name")).toString());
        row.insert(QStringLiteral("ok"), count >= 0);
        row.insert(QStringLiteral("countText"), count >= 0 ? QString::number(count) : QStringLiteral("нет входа"));
        Q_UNUSED(shown);
        rows.push_back(row);
    }
    return rows;
}

} // namespace

MailClient::MailClient(QObject *parent)
    : QObject(parent)
{
}

void MailClient::setAccounts(const QVariantList &accounts)
{
    m_accounts = accounts;
}

void MailClient::refresh()
{
    if (m_busy)
        return;
    bool configured = false;
    for (const QVariant &item : m_accounts) {
        const QVariantMap row = item.toMap();
        if (!row.value(QStringLiteral("user")).toString().isEmpty()
            && !row.value(QStringLiteral("password")).toString().isEmpty()
            && !row.value(QStringLiteral("host")).toString().isEmpty()) {
            configured = true;
            break;
        }
    }
    if (!configured) {
        emit ready({}, false);
        return;
    }
    m_busy = true;
    const QVariantList accounts = m_accounts;
    auto *watcher = new QFutureWatcher<QVariantList>(this);
    connect(watcher, &QFutureWatcher<QVariantList>::finished, this, [this, watcher] {
        m_busy = false;
        const QVariantList rows = watcher->result();
        watcher->deleteLater();
        emit ready(rows, true);
    });
    watcher->setFuture(QtConcurrent::run(checkAccounts, accounts));
}
