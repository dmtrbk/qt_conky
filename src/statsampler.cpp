#include "statsampler.h"

#include "formatutil.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QThread>
#include <QTimer>

#include <algorithm>
#include <sys/statvfs.h>

namespace {

QString readText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

QHash<QString, quint64> meminfoKb()
{
    QHash<QString, quint64> values;
    for (const QString &line : readText(QStringLiteral("/proc/meminfo")).split(QLatin1Char('\n'))) {
        const int colon = line.indexOf(QLatin1Char(':'));
        if (colon < 0)
            continue;
        values.insert(line.left(colon), line.mid(colon + 1).trimmed().section(QLatin1Char(' '), 0, 0).toULongLong());
    }
    return values;
}

QString uptimeText()
{
    const double seconds = readText(QStringLiteral("/proc/uptime")).section(QLatin1Char(' '), 0, 0).toDouble();
    const qint64 total = static_cast<qint64>(seconds);
    const qint64 days = total / 86400;
    const qint64 hours = (total % 86400) / 3600;
    const qint64 minutes = (total % 3600) / 60;
    QStringList parts;
    if (days > 0)
        parts << QString::number(days) + QStringLiteral("д");
    if (days > 0 || hours > 0)
        parts << QString::number(hours) + QStringLiteral("ч");
    parts << QString::number(minutes) + QStringLiteral("м");
    return parts.join(QLatin1Char(' '));
}

QString runProgram(const QString &program, const QStringList &args, int timeoutMs)
{
    QProcess process;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process.setProcessEnvironment(env);
    process.start(program, args);
    if (!process.waitForStarted(1000))
        return {};
    process.waitForFinished(timeoutMs);
    return QString::fromUtf8(process.readAllStandardOutput());
}

QVariantList topProcesses(const QString &sortKey, int limit)
{
    const QString output = runProgram(QStringLiteral("ps"),
                                      {QStringLiteral("-eo"), QStringLiteral("pid=,pcpu=,rss=,comm="),
                                       QStringLiteral("--sort=-") + sortKey},
                                      2000);
    QVariantList rows;
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty())
            continue;
        const QStringList parts = trimmed.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() < 4)
            continue;
        const QString name = parts.mid(3).join(QLatin1Char(' '));
        if (name.startsWith(QLatin1Char('[')))
            continue;
        QVariantMap row;
        row.insert(QStringLiteral("pid"), parts.at(0));
        row.insert(QStringLiteral("cpu"), QString::number(parts.at(1).toDouble(), 'f', 1));
        row.insert(QStringLiteral("mem"), humanBytes(parts.at(2).toDouble() * 1024.0));
        row.insert(QStringLiteral("name"), name.left(18));
        rows.push_back(row);
        if (rows.size() >= limit)
            break;
    }
    return rows;
}

QString diskBase(QString device)
{
    if (device.startsWith(QStringLiteral("/dev/")))
        device = device.mid(5);
    static const QRegularExpression nvme(QStringLiteral("^(nvme\\d+n\\d+)p\\d+$"));
    static const QRegularExpression mmc(QStringLiteral("^(mmcblk\\d+)p\\d+$"));
    static const QRegularExpression sd(QStringLiteral("^(sd[a-z]+|vd[a-z]+|hd[a-z]+|xvd[a-z]+)\\d+$"));
    const QRegularExpressionMatch nvmeMatch = nvme.match(device);
    if (nvmeMatch.hasMatch())
        return nvmeMatch.captured(1);
    const QRegularExpressionMatch mmcMatch = mmc.match(device);
    if (mmcMatch.hasMatch())
        return mmcMatch.captured(1);
    const QRegularExpressionMatch sdMatch = sd.match(device);
    if (sdMatch.hasMatch())
        return sdMatch.captured(1);
    return device;
}

QString rootDevice()
{
    for (const QString &line : readText(QStringLiteral("/proc/mounts")).split(QLatin1Char('\n'))) {
        const QStringList parts = line.split(QLatin1Char(' '));
        if (parts.size() >= 2 && parts.at(1) == QLatin1String("/"))
            return parts.at(0);
    }
    return {};
}

QHash<int, int> coreTemperatures()
{
    QHash<int, int> temps;
    const QDir dir(QStringLiteral("/sys/class/hwmon"));
    for (const QString &entry : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = dir.filePath(entry);
        if (readText(base + QStringLiteral("/name")).trimmed() != QLatin1String("coretemp"))
            continue;
        for (int index = 1; index <= 16; ++index) {
            const QString label = readText(base + QStringLiteral("/temp%1_label").arg(index)).trimmed();
            if (!label.startsWith(QLatin1String("Core ")))
                continue;
            const int core = label.section(QLatin1Char(' '), 1, 1).toInt();
            const int milli = readText(base + QStringLiteral("/temp%1_input").arg(index)).trimmed().toInt();
            if (milli > 0)
                temps.insert(core, milli / 1000);
        }
    }
    return temps;
}

int fanRpm()
{
    const QDir dir(QStringLiteral("/sys/class/hwmon"));
    int fallback = -1;
    for (const QString &entry : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = dir.filePath(entry);
        const QString input = readText(base + QStringLiteral("/fan1_input")).trimmed();
        if (input.isEmpty())
            continue;
        const int rpm = input.toInt();
        const QString name = readText(base + QStringLiteral("/name")).trimmed();
        if (name.contains(QLatin1String("asus")) || name.contains(QLatin1String("cpu")))
            return rpm;
        if (fallback < 0)
            fallback = rpm;
    }
    return fallback;
}

QString batteryStatus(const QString &raw)
{
    if (raw == QLatin1String("Charging"))
        return QStringLiteral("заряжается");
    if (raw == QLatin1String("Discharging"))
        return QStringLiteral("разряжается");
    if (raw == QLatin1String("Full"))
        return QStringLiteral("полная");
    if (raw == QLatin1String("Not charging"))
        return QStringLiteral("не заряжается");
    return raw.isEmpty() ? QStringLiteral("нет батареи") : raw;
}

QString formatDuration(double seconds)
{
    if (seconds <= 0 || seconds > 48 * 3600)
        return QStringLiteral("—");
    const int total = static_cast<int>(seconds);
    return QStringLiteral("%1:%2")
        .arg(total / 3600)
        .arg(QString::number((total % 3600) / 60).rightJustified(2, QLatin1Char('0')));
}

int portOf(const QString &address)
{
    const int colon = address.lastIndexOf(QLatin1Char(':'));
    if (colon < 0)
        return -1;
    return address.mid(colon + 1).toInt();
}

void pushHist(QList<double> *hist, double value)
{
    hist->push_back(value);
    while (hist->size() > 36)
        hist->removeFirst();
}

QVariantList histList(const QList<double> &hist)
{
    QVariantList list;
    for (double value : hist)
        list.push_back(value);
    return list;
}

} // namespace

StatSampler::StatSampler(QObject *parent)
    : QObject(parent)
{
}

void StatSampler::setOverrides(const QString &iface, const QString &disk)
{
    m_ifaceOverride = iface.trimmed();
    m_diskOverride = disk.trimmed();
}

void StatSampler::start()
{
    sample();
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &StatSampler::sample);
    timer->start(3000);
}

void StatSampler::sample()
{
    if (m_busy)
        return;
    m_busy = true;
    Raw now = readRaw();
    if (!m_havePrev) {
        m_prev = now;
        m_clock.start();
        QThread::msleep(300);
        now = readRaw();
    }
    double dt = m_clock.restart() / 1000.0;
    if (dt < 0.05)
        dt = 0.05;
    const QVariantMap stats = build(now, dt);
    m_prev = now;
    m_havePrev = true;
    m_busy = false;
    emit sampled(stats);
}

StatSampler::Raw StatSampler::readRaw() const
{
    Raw raw;
    for (const QString &line : readText(QStringLiteral("/proc/stat")).split(QLatin1Char('\n'))) {
        if (!line.startsWith(QLatin1String("cpu")) || line.startsWith(QLatin1String("cpu ")))
            continue;
        const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() < 8)
            continue;
        bool ok = false;
        const int index = parts.at(0).mid(3).toInt(&ok);
        if (!ok)
            continue;
        const quint64 user = parts.at(1).toULongLong();
        const quint64 nice = parts.at(2).toULongLong();
        const quint64 system = parts.at(3).toULongLong();
        const quint64 idle = parts.at(4).toULongLong();
        const quint64 iowait = parts.at(5).toULongLong();
        const quint64 irq = parts.at(6).toULongLong();
        const quint64 soft = parts.at(7).toULongLong();
        const quint64 steal = parts.size() > 8 ? parts.at(8).toULongLong() : 0;
        CpuTick tick;
        tick.busy = user + nice + system + irq + soft + steal;
        tick.total = tick.busy + idle + iowait;
        raw.cpu.insert(index, tick);
    }
    for (const QString &line : readText(QStringLiteral("/proc/diskstats")).split(QLatin1Char('\n'))) {
        const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() < 10)
            continue;
        raw.diskSectors.insert(parts.at(2), {parts.at(5).toULongLong(), parts.at(9).toULongLong()});
    }
    for (const QString &line : readText(QStringLiteral("/proc/net/dev")).split(QLatin1Char('\n'))) {
        const int colon = line.indexOf(QLatin1Char(':'));
        if (colon < 0)
            continue;
        const QString name = line.left(colon).trimmed();
        const QStringList parts = line.mid(colon + 1).split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() < 9)
            continue;
        raw.netBytes.insert(name, {parts.at(0).toULongLong(), parts.at(8).toULongLong()});
    }
    return raw;
}

QVariantMap StatSampler::build(const Raw &now, double dt)
{
    QVariantMap stats;
    stats.insert(QStringLiteral("kernel"), runProgram(QStringLiteral("uname"), {QStringLiteral("-r")}, 1000).trimmed());
    stats.insert(QStringLiteral("uptime"), uptimeText());
    const QString load = readText(QStringLiteral("/proc/loadavg")).section(QLatin1Char(' '), 0, 2);
    stats.insert(QStringLiteral("loadavg"), load);

    const QHash<QString, quint64> mem = meminfoKb();
    const quint64 total = mem.value(QStringLiteral("MemTotal"));
    const quint64 freeKb = mem.value(QStringLiteral("MemFree"));
    const quint64 buffers = mem.value(QStringLiteral("Buffers"));
    const quint64 cached = mem.value(QStringLiteral("Cached"));
    const quint64 used = total > freeKb + buffers + cached ? total - freeKb - buffers - cached : 0;
    stats.insert(QStringLiteral("memory"), QVariantMap{
        {QStringLiteral("total"), humanBytes(total * 1024.0)},
        {QStringLiteral("free"), humanBytes(freeKb * 1024.0)},
        {QStringLiteral("buffers"), humanBytes(buffers * 1024.0)},
        {QStringLiteral("cached"), humanBytes(cached * 1024.0)},
        {QStringLiteral("used"), humanBytes(used * 1024.0)},
    });

    QHash<int, int> coreOf;
    int currentCpu = -1;
    for (const QString &line : readText(QStringLiteral("/proc/cpuinfo")).split(QLatin1Char('\n'))) {
        if (line.startsWith(QLatin1String("processor")))
            currentCpu = line.section(QLatin1Char(':'), 1).trimmed().toInt();
        else if (line.startsWith(QLatin1String("core id")) && currentCpu >= 0)
            coreOf.insert(currentCpu, line.section(QLatin1Char(':'), 1).trimmed().toInt());
    }
    const QHash<int, int> temps = coreTemperatures();
    QVariantList cores;
    QList<int> cpuIndexes = now.cpu.keys();
    std::sort(cpuIndexes.begin(), cpuIndexes.end());
    for (int index : cpuIndexes) {
        const CpuTick current = now.cpu.value(index);
        const CpuTick previous = m_prev.cpu.value(index);
        const quint64 busyDelta = current.busy - previous.busy;
        const quint64 totalDelta = current.total - previous.total;
        const double loadPct = totalDelta > 0 ? 100.0 * busyDelta / totalDelta : 0;
        pushHist(&m_cpuHist[index], loadPct);
        const QString freqPath = QStringLiteral("/sys/devices/system/cpu/cpu%1/cpufreq/scaling_cur_freq").arg(index);
        int mhz = readText(freqPath).trimmed().toInt() / 1000;
        if (mhz <= 0)
            mhz = 0;
        const int temp = temps.value(coreOf.value(index, index), -1);
        cores.push_back(QVariantMap{
            {QStringLiteral("label"), QStringLiteral("CPU %1").arg(index)},
            {QStringLiteral("mhz"), mhz > 0 ? QString::number(mhz) : QStringLiteral("—")},
            {QStringLiteral("load"), QString::number(qRound(loadPct))},
            {QStringLiteral("temp"), temp >= 0 ? QString::number(temp) + QStringLiteral("°") : QStringLiteral("—")},
            {QStringLiteral("history"), histList(m_cpuHist.value(index))},
        });
    }
    stats.insert(QStringLiteral("cores"), cores);

    const int rpm = fanRpm();
    stats.insert(QStringLiteral("fan"), rpm >= 0 ? QString::number(rpm) + QStringLiteral(" RPM") : QString());
    stats.insert(QStringLiteral("topCpu"), topProcesses(QStringLiteral("pcpu"), 3));
    stats.insert(QStringLiteral("topMem"), topProcesses(QStringLiteral("rss"), 5));

    QString disk = m_diskOverride.isEmpty() ? diskBase(rootDevice()) : m_diskOverride;
    const auto sectors = now.diskSectors.value(disk);
    const auto prevSectors = m_prev.diskSectors.value(disk);
    const double readRate = (sectors.first - prevSectors.first) * 512.0 / dt;
    const double writeRate = (sectors.second - prevSectors.second) * 512.0 / dt;
    pushHist(&m_readHist, qMax(0.0, readRate));
    pushHist(&m_writeHist, qMax(0.0, writeRate));
    stats.insert(QStringLiteral("diskio"), QVariantMap{
        {QStringLiteral("device"), disk},
        {QStringLiteral("read"), humanRate(qMax(0.0, readRate))},
        {QStringLiteral("write"), humanRate(qMax(0.0, writeRate))},
        {QStringLiteral("readHist"), histList(m_readHist)},
        {QStringLiteral("writeHist"), histList(m_writeHist)},
    });

    QVariantList partitions;
    const QSet<QString> skipFs{
        QStringLiteral("proc"), QStringLiteral("sysfs"), QStringLiteral("devtmpfs"),
        QStringLiteral("devpts"), QStringLiteral("cgroup"), QStringLiteral("cgroup2"),
        QStringLiteral("securityfs"), QStringLiteral("pstore"), QStringLiteral("bpf"),
        QStringLiteral("autofs"), QStringLiteral("hugetlbfs"), QStringLiteral("debugfs"),
        QStringLiteral("tracefs"), QStringLiteral("mqueue"), QStringLiteral("configfs"),
        QStringLiteral("fusectl"), QStringLiteral("efivarfs"), QStringLiteral("binfmt_misc"),
        QStringLiteral("nsfs"), QStringLiteral("ramfs"), QStringLiteral("rpc_pipefs"),
        QStringLiteral("nfsd"), QStringLiteral("squashfs"), QStringLiteral("fuse.gvfsd-fuse"),
        QStringLiteral("fuse.portal")};
    for (const QString &line : readText(QStringLiteral("/proc/mounts")).split(QLatin1Char('\n'))) {
        const QStringList parts = line.split(QLatin1Char(' '));
        if (parts.size() < 3)
            continue;
        const QString source = parts.at(0);
        const QString mount = parts.at(1);
        const QString fs = parts.at(2);
        if (mount.startsWith(QLatin1String("/proc")) || mount.startsWith(QLatin1String("/sys"))
            || mount.startsWith(QLatin1String("/dev")) || mount.startsWith(QLatin1String("/run")))
            continue;
        if (source.contains(QLatin1String("zram")))
            continue;
        if (fs == QLatin1String("tmpfs") && mount != QLatin1String("/tmp"))
            continue;
        if (skipFs.contains(fs))
            continue;
        struct statvfs st {};
        if (statvfs(mount.toUtf8().constData(), &st) != 0 || st.f_blocks == 0)
            continue;
        const quint64 size = static_cast<quint64>(st.f_blocks) * st.f_frsize;
        const quint64 freeBlocks = static_cast<quint64>(st.f_bfree) * st.f_frsize;
        const quint64 avail = static_cast<quint64>(st.f_bavail) * st.f_frsize;
        const quint64 usedBytes = size > freeBlocks ? size - freeBlocks : 0;
        const int percent = size ? static_cast<int>(usedBytes * 100 / size) : 0;
        QString name = mount;
        if (mount.startsWith(QLatin1String("/run/media/")))
            name = mount.section(QLatin1Char('/'), -1);
        else if (mount.startsWith(QLatin1String("/mnt/")))
            name = source.section(QLatin1Char('/'), -1);
        partitions.push_back(QVariantMap{
            {QStringLiteral("name"), name},
            {QStringLiteral("free"), humanBytes(static_cast<double>(avail))},
            {QStringLiteral("used"), humanBytes(static_cast<double>(usedBytes))},
            {QStringLiteral("size"), humanBytes(static_cast<double>(size))},
            {QStringLiteral("percent"), percent},
        });
    }
    std::sort(partitions.begin(), partitions.end(), [](const QVariant &a, const QVariant &b) {
        const QString left = a.toMap().value(QStringLiteral("name")).toString();
        const QString right = b.toMap().value(QStringLiteral("name")).toString();
        if (left == QLatin1String("/"))
            return true;
        if (right == QLatin1String("/"))
            return false;
        return left < right;
    });
    stats.insert(QStringLiteral("partitions"), partitions);

    const quint64 swapTotal = mem.value(QStringLiteral("SwapTotal"));
    const quint64 swapFree = mem.value(QStringLiteral("SwapFree"));
    const quint64 swapUsed = swapTotal > swapFree ? swapTotal - swapFree : 0;
    const int swapPct = swapTotal ? static_cast<int>(swapUsed * 100 / swapTotal) : 0;
    stats.insert(QStringLiteral("swap"), QVariantMap{
        {QStringLiteral("total"), humanBytes(swapTotal * 1024.0)},
        {QStringLiteral("used"), humanBytes(swapUsed * 1024.0)},
        {QStringLiteral("percent"), swapPct},
    });

    QVariantMap battery;
    battery.insert(QStringLiteral("present"), false);
    const QDir supplies(QStringLiteral("/sys/class/power_supply"));
    QString batPath;
    bool acOnline = false;
    bool haveAc = false;
    for (const QString &entry : supplies.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = supplies.filePath(entry);
        const QString type = readText(base + QStringLiteral("/type")).trimmed();
        if (type == QLatin1String("Battery") && batPath.isEmpty())
            batPath = base;
        if (type == QLatin1String("Mains")) {
            haveAc = true;
            acOnline = readText(base + QStringLiteral("/online")).trimmed() == QLatin1String("1");
        }
    }
    if (!batPath.isEmpty()) {
        const int percent = readText(batPath + QStringLiteral("/capacity")).trimmed().toInt();
        const QString status = readText(batPath + QStringLiteral("/status")).trimmed();
        const double energyNow = readText(batPath + QStringLiteral("/energy_now")).trimmed().toDouble();
        const double energyFull = readText(batPath + QStringLiteral("/energy_full")).trimmed().toDouble();
        const double powerNow = readText(batPath + QStringLiteral("/power_now")).trimmed().toDouble();
        QString time = QStringLiteral("—");
        if (powerNow > 1) {
            if (status == QLatin1String("Discharging"))
                time = formatDuration(energyNow * 3600.0 / powerNow) + QStringLiteral(" осталось");
            else if (status == QLatin1String("Charging") && energyFull > energyNow)
                time = formatDuration((energyFull - energyNow) * 3600.0 / powerNow) + QStringLiteral(" до полной");
        }
        battery = QVariantMap{
            {QStringLiteral("present"), true},
            {QStringLiteral("percent"), percent},
            {QStringLiteral("status"), batteryStatus(status)},
            {QStringLiteral("adapter"), haveAc ? (acOnline ? QStringLiteral("подключён") : QStringLiteral("отключён"))
                                               : QStringLiteral("—")},
            {QStringLiteral("time"), time},
        };
    }
    stats.insert(QStringLiteral("battery"), battery);

    QString iface = m_ifaceOverride;
    QString gateway;
    for (const QString &line : readText(QStringLiteral("/proc/net/route")).split(QLatin1Char('\n'))) {
        const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.size() < 3 || parts.at(1) != QLatin1String("00000000"))
            continue;
        if (iface.isEmpty())
            iface = parts.at(0);
        bool ok = false;
        const quint32 hex = parts.at(2).toUInt(&ok, 16);
        if (ok)
            gateway = QStringLiteral("%1.%2.%3.%4")
                          .arg(hex & 0xff)
                          .arg((hex >> 8) & 0xff)
                          .arg((hex >> 16) & 0xff)
                          .arg((hex >> 24) & 0xff);
        if (m_ifaceOverride.isEmpty() || parts.at(0) == m_ifaceOverride)
            break;
    }
    QString ip;
    const QNetworkInterface nic = QNetworkInterface::interfaceFromName(iface);
    for (const QNetworkAddressEntry &entry : nic.addressEntries()) {
        if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol) {
            ip = entry.ip().toString();
            break;
        }
    }
    QStringList dns;
    for (const QString &line : readText(QStringLiteral("/etc/resolv.conf")).split(QLatin1Char('\n'))) {
        if (line.startsWith(QLatin1String("nameserver")))
            dns << line.section(QRegularExpression(QStringLiteral("\\s+")), 1, 1);
    }
    QString ssid;
    int signal = -1;
    bool wifi = QFile::exists(QStringLiteral("/sys/class/net/") + iface + QStringLiteral("/wireless"))
        || readText(QStringLiteral("/proc/net/wireless")).contains(iface);
    if (wifi && !iface.isEmpty()) {
        const QString link = runProgram(QStringLiteral("iw"), {QStringLiteral("dev"), iface, QStringLiteral("link")}, 1500);
        for (const QString &line : link.split(QLatin1Char('\n'))) {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith(QLatin1String("SSID:")))
                ssid = trimmed.section(QLatin1Char(':'), 1).trimmed();
        }
        for (const QString &line : readText(QStringLiteral("/proc/net/wireless")).split(QLatin1Char('\n'))) {
            if (!line.contains(iface))
                continue;
            const QStringList parts = line.mid(line.indexOf(QLatin1Char(':')) + 1)
                                          .split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 2) {
                signal = qBound(0, static_cast<int>(parts.at(1).toDouble() / 70.0 * 100.0), 100);
            }
        }
    }
    const auto bytes = now.netBytes.value(iface);
    const auto prevBytes = m_prev.netBytes.value(iface);
    const double down = (bytes.first - prevBytes.first) / dt;
    const double up = (bytes.second - prevBytes.second) / dt;
    pushHist(&m_downHist, qMax(0.0, down));
    pushHist(&m_upHist, qMax(0.0, up));
    stats.insert(QStringLiteral("network"), QVariantMap{
        {QStringLiteral("iface"), iface},
        {QStringLiteral("wifi"), wifi},
        {QStringLiteral("ssid"), ssid.isEmpty() ? QStringLiteral("—") : ssid},
        {QStringLiteral("ip"), ip.isEmpty() ? QStringLiteral("—") : ip},
        {QStringLiteral("gateway"), gateway.isEmpty() ? QStringLiteral("—") : gateway},
        {QStringLiteral("dns"), dns.isEmpty() ? QStringLiteral("—") : dns.mid(0, 3).join(QStringLiteral(", "))},
        {QStringLiteral("signal"), signal},
        {QStringLiteral("down"), humanRate(qMax(0.0, down))},
        {QStringLiteral("up"), humanRate(qMax(0.0, up))},
        {QStringLiteral("totalDown"), humanBytes(static_cast<double>(bytes.first))},
        {QStringLiteral("totalUp"), humanBytes(static_cast<double>(bytes.second))},
        {QStringLiteral("downHist"), histList(m_downHist)},
        {QStringLiteral("upHist"), histList(m_upHist)},
    });

    int inbound = 0;
    int outbound = 0;
    QVariantList connections;
    static const QRegularExpression rowRe(
        QStringLiteral("^(tcp|udp)\\s+(\\S+)\\s+\\d+\\s+\\d+\\s+(\\S+)\\s+(\\S+)(?:\\s+users:\\(\\(\"([^\"]*)\")?"));
    const QString ss = runProgram(QStringLiteral("ss"), {QStringLiteral("-H"), QStringLiteral("-ntup")}, 2000);
    for (const QString &line : ss.split(QLatin1Char('\n'))) {
        const QRegularExpressionMatch match = rowRe.match(line.trimmed());
        if (!match.hasMatch())
            continue;
        const QString proto = match.captured(1);
        const QString state = match.captured(2);
        const QString local = match.captured(3);
        const QString peer = match.captured(4);
        const QString name = match.captured(5);
        const int port = portOf(local);
        if (proto == QLatin1String("tcp") && state == QLatin1String("ESTAB")) {
            if (port > 0 && port < 32768)
                ++inbound;
            else if (port >= 32768 && port <= 61000)
                ++outbound;
        }
        if (connections.size() < 5 && proto == QLatin1String("tcp") && state == QLatin1String("ESTAB")) {
            connections.push_back(QVariantMap{
                {QStringLiteral("proto"), proto},
                {QStringLiteral("peer"), peer},
                {QStringLiteral("name"), name.isEmpty() ? QStringLiteral("—") : name.left(16)},
            });
        }
    }
    stats.insert(QStringLiteral("inbound"), inbound);
    stats.insert(QStringLiteral("outbound"), outbound);
    stats.insert(QStringLiteral("connections"), connections);

    QString music;
    const QString pgrep = runProgram(QStringLiteral("pgrep"), {QStringLiteral("-x"), QStringLiteral("audacious")}, 800);
    if (!pgrep.trimmed().isEmpty())
        music = runProgram(QStringLiteral("audtool"), {QStringLiteral("--current-song")}, 800).trimmed();
    stats.insert(QStringLiteral("music"), music);
    return stats;
}
