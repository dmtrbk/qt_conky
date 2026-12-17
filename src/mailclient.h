#pragma once

#include <QObject>
#include <QVariantList>

class MailClient : public QObject
{
    Q_OBJECT
public:
    explicit MailClient(QObject *parent = nullptr);

    void setAccounts(const QVariantList &accounts);
    void refresh();

signals:
    void ready(const QVariantList &rows, bool configured);

private:
    QVariantList m_accounts;
    bool m_busy = false;
};
