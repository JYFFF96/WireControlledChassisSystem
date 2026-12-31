#include "backend.h"
#include "transporthub.h"

#include <QDateTime>
#include <QDebug>
#include <QRegularExpression>
#include <QSet>

Backend::Backend(QObject* parent)
    : QObject(parent)
{
    m_lastConfigTime = QDateTime::currentDateTime();
    loadAll();
    updateStatusText();
}

void Backend::loadAll()
{
    m_states.clear();
    emit statesChanged();
}

void Backend::markConfigChanged()
{
    m_lastConfigTime = QDateTime::currentDateTime();
}

bool Backend::setFaultCommon(const QString& key, bool on)
{
    if (key.isEmpty()) {
        return false;
    }

    const bool old = m_states.value(key, false).toBool();
    if (old == on) {
        return false;
    }

    m_states.insert(key, on);
    markConfigChanged();

    emit statesChanged();
    updateStatusText();
    return true;
}

bool Backend::setFaultSilent(const QString& key, bool on)
{
    const bool changed = setFaultCommon(key, on);
    if (changed) {
        qDebug() << "[Backend] setFaultSilent" << key << on;
    }
    return changed;
}

void Backend::applyStates(const QVariantMap& batch)
{
    if (batch.isEmpty()) {
        return;
    }

    bool anyChanged = false;

    for (auto it = batch.constBegin(); it != batch.constEnd(); ++it) {
        const QString key = it.key();
        const bool on = it.value().toBool();
        const bool old = m_states.value(key, false).toBool();
        if (old == on) {
            continue;
        }

        m_states.insert(key, on);
        anyChanged = true;
    }

    if (anyChanged) {
        markConfigChanged();
        emit statesChanged();
        updateStatusText();
    }
}

void Backend::sendRaw(const QString& frame)
{
    if (m_hub) {
        m_hub->sendRaw(frame);
    }
}

void Backend::resetAllStates()
{
    bool anyChanged = false;

    for (auto it = m_states.begin(); it != m_states.end(); ++it) {
        if (it.value().toBool()) {
            it.value() = false;
            anyChanged = true;
        }
    }

    if (anyChanged) {
        markConfigChanged();
        emit statesChanged();
        updateStatusText();
    }
}

void Backend::requestIRead()
{
    sendRaw(QStringLiteral("#READ;%"));
}

bool Backend::applyIreadFrame(const QString& frame)
{
    const QString text = frame.trimmed();
    if (text.startsWith(QStringLiteral("#DIAG"), Qt::CaseInsensitive)) {
        return applyDiagFrame(QString(), text);
    }
    return applyStatusFrame(text);
}

void Backend::setFaultDefinitions(const QVariantList& faults)
{
    m_faultDefinitions = faults;
    m_faultMetas.clear();
    m_faultMetas.reserve(faults.size());

    for (const QVariant& v : faults) {
        const QVariantMap f = v.toMap();
        FaultMeta meta;
        meta.key = f.value(QStringLiteral("key")).toString();
        meta.text = f.value(QStringLiteral("text")).toString();
        meta.point = pointNameFromText(meta.text);
        meta.systemName = systemNameFromKey(meta.key);
        meta.boardId = f.value(QStringLiteral("boardId")).toString().toInt();
        meta.relayIndex = f.value(QStringLiteral("relayIndex")).toString().toInt();
        meta.line = f.value(QStringLiteral("line")).toString().toInt();
        meta.faultType = f.value(QStringLiteral("faultType")).toString();
        if (!meta.key.isEmpty() && meta.boardId > 0 && meta.relayIndex > 0) {
            m_faultMetas.push_back(meta);
        }
    }
}

bool Backend::applyStatusFrame(const QString& frame)
{
    QString text = frame.trimmed();
    if (text.isEmpty()) {
        return false;
    }

    if (text.startsWith(QStringLiteral("#DIAG"), Qt::CaseInsensitive)) {
        return applyDiagFrame(QString(), text);
    }

    appLog(QStringLiteral("[报文] 收到: %1").arg(text));
    updateLastBoardNameFromFrame(text);

    text.remove(QLatin1Char('#'));
    text.remove(QLatin1Char('%'));

    bool parsedAny = false;
    const QStringList parts = text.split(QLatin1Char('$'), Qt::SkipEmptyParts);
    for (QString part : parts) {
        part = part.trimmed();
        if (part.isEmpty()) {
            continue;
        }

        if (parseOneStatusFrame(part)) {
            parsedAny = true;
        }
    }

    return parsedAny;
}

bool Backend::parseOneStatusFrame(const QString& frame)
{
    const QRegularExpression statusRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*T\s*:\s*(\d+)\s*;\s*RS\s*:\s*([0-9,\s]+)\s*;?)"));
    QRegularExpressionMatch m = statusRe.match(frame);
    if (m.hasMatch()) {
        const int boardId = m.captured(1).toInt();
        const QStringList rsList = m.captured(3).split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (int i = 0; i < rsList.size(); ++i) {
            const int relayIndex = i + 1;
            const int rs = rsList.at(i).trimmed().toInt();
            applyGroupStateFromDevice(boardId, relayIndex, rs);
        }
        return true;
    }

    const QRegularExpression statusNoTRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*RS\s*:\s*([0-9,\s]+)\s*;?)"));
    m = statusNoTRe.match(frame);
    if (m.hasMatch()) {
        const int boardId = m.captured(1).toInt();
        const QStringList rsList = m.captured(2).split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (int i = 0; i < rsList.size(); ++i) {
            applyGroupStateFromDevice(boardId, i + 1, rsList.at(i).trimmed().toInt());
        }
        return true;
    }

    const QRegularExpression oneRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*R\s*:\s*(\d+)\s*;\s*RS\s*:\s*(\d+)\s*;?)"));
    m = oneRe.match(frame);
    if (m.hasMatch()) {
        applyGroupStateFromDevice(m.captured(1).toInt(),
                                  m.captured(2).toInt(),
                                  m.captured(3).toInt());
        return true;
    }

    return false;
}

void Backend::applyGroupStateFromDevice(int boardId, int relayIndex, int rs)
{
    QVariantMap batch;

    auto isTargetGroup = [boardId, relayIndex](const QVariantMap& f) {
        return f.value(QStringLiteral("boardId")).toString().toInt() == boardId
                && f.value(QStringLiteral("relayIndex")).toString().toInt() == relayIndex;
    };

    for (const QVariant& v : m_faultDefinitions) {
        const QVariantMap f = v.toMap();
        if (!isTargetGroup(f)) {
            continue;
        }
        const QString key = f.value(QStringLiteral("key")).toString();
        if (!key.isEmpty()) {
            batch.insert(key, false);
        }
    }

    auto turnOn = [&](int line, const QString& faultType) {
        for (const QVariant& v : m_faultDefinitions) {
            const QVariantMap f = v.toMap();
            if (!isTargetGroup(f)) {
                continue;
            }
            if (f.value(QStringLiteral("line")).toString().toInt() != line) {
                continue;
            }
            if (f.value(QStringLiteral("faultType")).toString() != faultType) {
                continue;
            }

            const QString key = f.value(QStringLiteral("key")).toString();
            if (!key.isEmpty()) {
                batch.insert(key, true);
            }
        }
    };

    switch (rs) {
    case 0: break;
    case 1: turnOn(1, QStringLiteral("open")); break;
    case 2: turnOn(2, QStringLiteral("open")); break;
    case 3: turnOn(1, QStringLiteral("open")); turnOn(2, QStringLiteral("open")); break;
    case 4: turnOn(1, QStringLiteral("short")); turnOn(2, QStringLiteral("short")); break;
    case 5: turnOn(1, QStringLiteral("loose")); break;
    case 6: turnOn(2, QStringLiteral("loose")); break;
    case 7: turnOn(1, QStringLiteral("loose")); turnOn(2, QStringLiteral("loose")); break;
    case 8: turnOn(1, QStringLiteral("loose")); turnOn(2, QStringLiteral("open")); break;
    case 9: turnOn(1, QStringLiteral("open")); turnOn(2, QStringLiteral("loose")); break;
    default: break;
    }

    bool anyChanged = false;
    for (auto it = batch.constBegin(); it != batch.constEnd(); ++it) {
        const bool oldValue = m_states.value(it.key(), false).toBool();
        const bool newValue = it.value().toBool();
        if (oldValue != newValue) {
            m_states.insert(it.key(), newValue);
            anyChanged = true;
        }
    }

    if (anyChanged) {
        emit statesChanged();
        updateStatusText();
    }
}

QString Backend::rsDescription(int rs) const
{
    switch (rs) {
    case 0: return QStringLiteral("无故障");
    case 1: return QStringLiteral("第一根线断路");
    case 2: return QStringLiteral("第二根线断路");
    case 3: return QStringLiteral("两根线断路");
    case 4: return QStringLiteral("两根线短路");
    case 5: return QStringLiteral("第一根线虚接");
    case 6: return QStringLiteral("第二根线虚接");
    case 7: return QStringLiteral("两根线虚接");
    case 8: return QStringLiteral("第一根线虚接，第二根线断路");
    case 9: return QStringLiteral("第一根线断路，第二根线虚接");
    default: return QStringLiteral("未知故障");
    }
}

QString Backend::normalizeIp(const QString& ip) const
{
    QString s = ip.trimmed();
    if (s.startsWith(QStringLiteral("::ffff:"))) {
        s = s.mid(7);
    }
    const int colon = s.indexOf(QLatin1Char(':'));
    if (colon > 0 && s.count(QLatin1Char(':')) == 1) {
        s = s.left(colon);
    }
    return s;
}

QString Backend::deviceNameForIp(const QString& ip) const
{
    const QString key = normalizeIp(ip);
    const QString name = m_deviceNameMap.value(key).toString().trimmed();
    return name.isEmpty() ? key : name;
}

void Backend::setDeviceNameMap(const QVariantMap& names)
{
    m_deviceNameMap = names;
    bool changed = false;
    for (QVariant& itemVar : m_diagResults) {
        QVariantMap item = itemVar.toMap();
        const QString ip = item.value(QStringLiteral("ip")).toString();
        const QString name = deviceNameForIp(ip);
        if (item.value(QStringLiteral("deviceName")).toString() != name) {
            item.insert(QStringLiteral("deviceName"), name);
            itemVar = item;
            changed = true;
        }
    }
    if (changed) {
        emit diagResultsChanged();
    }
}

QString Backend::formatDuration(qint64 seconds) const
{
    if (seconds < 0) {
        seconds = 0;
    }
    const qint64 minutes = seconds / 60;
    const qint64 secs = seconds % 60;
    return QStringLiteral("%1′%2″").arg(minutes).arg(secs, 2, 10, QLatin1Char('0'));
}

QString Backend::faultTypeName(const QString& faultType) const
{
    if (faultType == QStringLiteral("short")) return QStringLiteral("短路");
    if (faultType == QStringLiteral("open")) return QStringLiteral("断路");
    if (faultType == QStringLiteral("loose")) return QStringLiteral("虚接");
    return QStringLiteral("未设置");
}

QString Backend::systemNameFromKey(const QString& key) const
{
    const QString prefix = key.section(QLatin1Char('.'), 0, 0).toLower();
    if (prefix == QStringLiteral("vcu")) return QStringLiteral("整车控制器VCU");
    if (prefix == QStringLiteral("bms")) return QStringLiteral("电池管理系统BMS");
    if (prefix == QStringLiteral("mcu")) return QStringLiteral("线控驱动系统MCU");
    if (prefix == QStringLiteral("ehb")) return QStringLiteral("线控制动系统EHB");
    if (prefix == QStringLiteral("swb")) return QStringLiteral("线控转向系统SWB");
    return prefix.toUpper();
}

QString Backend::pointNameFromText(const QString& text) const
{
    QString p = text;
    const int idx = p.lastIndexOf(QLatin1Char('-'));
    if (idx > 0) {
        p = p.left(idx);
    }
    return p.trimmed();
}

QString Backend::groupKey(int boardId, int relayIndex) const
{
    return QStringLiteral("%1_%2").arg(boardId).arg(relayIndex);
}

QHash<QString, int> Backend::parseRsMap(const QString& text) const
{
    QHash<QString, int> ret;
    QString content = text.trimmed();
    content.remove(QLatin1Char('#'));
    content.remove(QLatin1Char('%'));

    const QStringList parts = content.split(QLatin1Char('$'), Qt::SkipEmptyParts);
    const QRegularExpression listRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*(?:T\s*:\s*\d+\s*;\s*)?RS\s*:\s*([0-9,\s]+)\s*;?)"));
    const QRegularExpression oneRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*R\s*:\s*(\d+)\s*;\s*RS\s*:\s*(\d+)\s*;?)"));

    for (QString part : parts) {
        part = part.trimmed();
        if (part.startsWith(QLatin1Char('#'))) part.remove(0, 1);
        QRegularExpressionMatch m = listRe.match(part);
        if (m.hasMatch()) {
            const int boardId = m.captured(1).toInt();
            const QStringList list = m.captured(2).split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (int i = 0; i < list.size(); ++i) {
                ret.insert(groupKey(boardId, i + 1), list.at(i).trimmed().toInt());
            }
            continue;
        }

        m = oneRe.match(part);
        if (m.hasMatch()) {
            ret.insert(groupKey(m.captured(1).toInt(), m.captured(2).toInt()), m.captured(3).toInt());
        }
    }

    return ret;
}

QString Backend::lineFaultFromRs(int rs, int line) const
{
    switch (rs) {
    case 1: return line == 1 ? QStringLiteral("open") : QString();
    case 2: return line == 2 ? QStringLiteral("open") : QString();
    case 3: return QStringLiteral("open");
    case 4: return QStringLiteral("short");
    case 5: return line == 1 ? QStringLiteral("loose") : QString();
    case 6: return line == 2 ? QStringLiteral("loose") : QString();
    case 7: return QStringLiteral("loose");
    case 8: return line == 1 ? QStringLiteral("loose") : (line == 2 ? QStringLiteral("open") : QString());
    case 9: return line == 1 ? QStringLiteral("open") : (line == 2 ? QStringLiteral("loose") : QString());
    default: return QString();
    }
}

QVariantList Backend::buildDetailResults(const QHash<QString, int>& expected,
                                         const QHash<QString, int>& actual) const
{
    QVariantList rows;
    QSet<QString> seen;

    for (const FaultMeta& meta : m_faultMetas) {
        const QString uniqueLine = groupKey(meta.boardId, meta.relayIndex) + QStringLiteral("_%1_%2_%3").arg(meta.line).arg(meta.point, meta.systemName);
        if (seen.contains(uniqueLine)) {
            continue;
        }
        seen.insert(uniqueLine);

        const QString g = groupKey(meta.boardId, meta.relayIndex);
        const QString expectType = lineFaultFromRs(expected.value(g, 0), meta.line);
        const QString actualType = lineFaultFromRs(actual.value(g, 0), meta.line);
        const bool ok = (expectType == actualType);

        QVariantMap row;
        row.insert(QStringLiteral("index"), rows.size() + 1);
        row.insert(QStringLiteral("systemName"), meta.systemName);
        row.insert(QStringLiteral("pointName"), meta.point);
        row.insert(QStringLiteral("faultType"), faultTypeName(actualType));      // 报文解析得到的实际故障
        row.insert(QStringLiteral("faultDiagnosis"), expectType.isEmpty() ? QStringLiteral("未选择") : faultTypeName(expectType));
        row.insert(QStringLiteral("diagnosisResult"), ok ? QStringLiteral("正确") : QStringLiteral("错误"));
        row.insert(QStringLiteral("ok"), ok);
        rows.append(row);
    }

    return rows;
}

QVariantList Backend::buildSystemResults(const QVariantList& details) const
{
    const QStringList order {
        QStringLiteral("整车控制器VCU"),
        QStringLiteral("电池管理系统BMS"),
        QStringLiteral("线控驱动系统MCU"),
        QStringLiteral("线控制动系统EHB"),
        QStringLiteral("线控转向系统SWB")
    };

    QVariantList rows;
    for (const QString& sys : order) {
        bool hasAny = false;
        bool ok = true;
        for (const QVariant& v : details) {
            const QVariantMap d = v.toMap();
            if (d.value(QStringLiteral("systemName")).toString() != sys) {
                continue;
            }
            hasAny = true;
            if (!d.value(QStringLiteral("ok")).toBool()) {
                ok = false;
            }
        }
        if (!hasAny) {
            continue;
        }

        QVariantMap row;
        row.insert(QStringLiteral("index"), rows.size() + 1);
        row.insert(QStringLiteral("systemName"), sys);
        row.insert(QStringLiteral("diagnosisResult"), ok ? QStringLiteral("正确") : QStringLiteral("错误"));
        row.insert(QStringLiteral("ok"), ok);
        rows.append(row);
    }
    return rows;
}

bool Backend::splitDiagFrame(const QString& frame,
                             QString* expectedText,
                             QString* actualText) const
{
    QString text = frame.trimmed();

    if (text.startsWith(QLatin1Char('#'))) {
        text.remove(0, 1);
    }

    if (text.endsWith(QLatin1Char('%'))) {
        text.chop(1);
    }

    text = text.trimmed();

    const int diagIndex = text.indexOf(QStringLiteral("DIAG;E:"), 0, Qt::CaseInsensitive);
    if (diagIndex >= 0) {
        text = text.mid(diagIndex + QStringLiteral("DIAG;E:").length()).trimmed();
    } else if (text.startsWith(QStringLiteral("DIAG"), Qt::CaseInsensitive)) {
        text = text.mid(4).trimmed();

        while (text.startsWith(QLatin1Char(';')) || text.startsWith(QLatin1Char(':'))) {
            text.remove(0, 1);
        }

        if (text.startsWith(QStringLiteral("E:"), Qt::CaseInsensitive)) {
            text = text.mid(2).trimmed();
        }
    } else {
        return false;
    }

    // 关键：只找真正的 ;;A: / ;A: / $A:，不要把 A 后面的 DIAG;E: 当成新的 E 段
    int actualIndex = text.indexOf(QStringLiteral(";;A:"), 0, Qt::CaseInsensitive);
    int markerLen = 4;

    if (actualIndex < 0) {
        actualIndex = text.indexOf(QStringLiteral(";A:"), 0, Qt::CaseInsensitive);
        markerLen = 3;
    }

    if (actualIndex < 0) {
        actualIndex = text.indexOf(QStringLiteral("$A:"), 0, Qt::CaseInsensitive);
        markerLen = 3;
    }

    if (actualIndex < 0) {
        return false;
    }

    QString e = text.left(actualIndex).trimmed();
    QString a = text.mid(actualIndex + markerLen).trimmed();

    while (e.endsWith(QLatin1Char(';'))) {
        e.chop(1);
    }

    while (a.endsWith(QLatin1Char(';'))) {
        a.chop(1);
    }

    // 兼容 A:DIAG;E:ID:3;...
    if (a.startsWith(QStringLiteral("DIAG;E:"), Qt::CaseInsensitive)) {
        a = a.mid(QStringLiteral("DIAG;E:").length()).trimmed();
    } else if (a.startsWith(QStringLiteral("DIAG"), Qt::CaseInsensitive)) {
        a = a.mid(4).trimmed();

        while (a.startsWith(QLatin1Char(';')) || a.startsWith(QLatin1Char(':'))) {
            a.remove(0, 1);
        }

        if (a.startsWith(QStringLiteral("E:"), Qt::CaseInsensitive)) {
            a = a.mid(2).trimmed();
        }
    }

    while (a.endsWith(QLatin1Char(';'))) {
        a.chop(1);
    }

    if (e.isEmpty() || a.isEmpty()) {
        return false;
    }

    if (expectedText) {
        *expectedText = e;
    }

    if (actualText) {
        *actualText = a;
    }

    return true;
}

bool Backend::applyDiagFrame(const QString& ip, const QString& frame)
{
    QString expectedText;
    QString actualText;
    if (!splitDiagFrame(frame, &expectedText, &actualText)) {
        appLog(QStringLiteral("[诊断] DIAG报文解析失败"));
        return false;
    }

    const QDateTime recvTime = QDateTime::currentDateTime();
    const QHash<QString, int> expected = parseRsMap(expectedText);
    const QHash<QString, int> actual = parseRsMap(actualText);
    const QVariantList details = buildDetailResults(expected, actual);
    const QVariantList systems = buildSystemResults(details);

    bool allOk = true;
    for (const QVariant& v : systems) {
        if (!v.toMap().value(QStringLiteral("ok")).toBool()) {
            allOk = false;
            break;
        }
    }

    const QString cleanIp = normalizeIp(ip);
    QVariantMap item;
    item.insert(QStringLiteral("sequence"), m_diagResults.size() + 1);
    item.insert(QStringLiteral("ip"), cleanIp);
    item.insert(QStringLiteral("deviceName"), deviceNameForIp(cleanIp));
    item.insert(QStringLiteral("diagnosisTime"), formatDuration(m_lastConfigTime.secsTo(recvTime)));
    item.insert(QStringLiteral("diagnosisResult"), allOk ? QStringLiteral("正确") : QStringLiteral("错误"));
    item.insert(QStringLiteral("ok"), allOk);
    item.insert(QStringLiteral("receiveTime"), recvTime.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    item.insert(QStringLiteral("rawDiagPacket"), frame.trimmed());
    item.insert(QStringLiteral("systemResults"), systems);
    item.insert(QStringLiteral("detailResults"), details);
    m_diagResults.append(item);
    emit diagResultsChanged();

    appLog(QStringLiteral("[诊断] %1 %2").arg(item.value(QStringLiteral("deviceName")).toString(), item.value(QStringLiteral("diagnosisResult")).toString()));
    return true;
}

QVariantList Backend::diagSystemResults(int index) const
{
    if (index < 0 || index >= m_diagResults.size()) {
        return {};
    }
    return m_diagResults.at(index).toMap().value(QStringLiteral("systemResults")).toList();
}

QVariantList Backend::diagDetailResults(int index, const QString& systemName) const
{
    QVariantList ret;
    if (index < 0 || index >= m_diagResults.size()) {
        return ret;
    }
    const QVariantList all = m_diagResults.at(index).toMap().value(QStringLiteral("detailResults")).toList();
    for (const QVariant& v : all) {
        const QVariantMap row = v.toMap();
        if (row.value(QStringLiteral("systemName")).toString() == systemName) {
            ret.append(row);
        }
    }
    return ret;
}

void Backend::updateLastBoardNameFromFrame(const QString& frame)
{
    const QRegularExpression re(QStringLiteral(R"(^\s*#([^:;]+)[:;])"));
    const QRegularExpressionMatch match = re.match(frame);
    if (!match.hasMatch()) {
        return;
    }

    const QString name = match.captured(1).trimmed();
    if (name.isEmpty() || name == m_lastBoardName) {
        return;
    }

    m_lastBoardName = name;
    emit lastBoardNameChanged();
    qDebug() << "[Backend] board name from frame =" << m_lastBoardName;
}

void Backend::updateStatusText()
{
    int opened = 0;
    for (auto it = m_states.constBegin(); it != m_states.constEnd(); ++it) {
        if (it.value().toBool()) {
            ++opened;
        }
    }

    const QString text = opened == 0
            ? QStringLiteral("当前无故障开启")
            : QStringLiteral("当前已开启 %1 个故障开关").arg(opened);

    if (text == m_statusText) {
        return;
    }

    m_statusText = text;
    emit statusTextChanged();
}

QString Backend::logText() const
{
    return m_logBuffer.join(QStringLiteral("\n"));
}

void Backend::clearLog()
{
    if (m_logBuffer.isEmpty()) {
        return;
    }

    m_logBuffer.clear();
    emit logTextChanged();
}

void Backend::setLogMax(int n)
{
    m_logMax = qMax(10, n);
    if (m_logBuffer.size() > m_logMax) {
        m_logBuffer.erase(m_logBuffer.begin(),
                          m_logBuffer.begin() + (m_logBuffer.size() - m_logMax));
        emit logTextChanged();
    }
}

void Backend::appLog(const QString& line)
{
    const QString text = QStringLiteral("[%1] %2")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss")), line);

    m_logBuffer.push_back(text);
    if (m_logBuffer.size() > m_logMax) {
        m_logBuffer.erase(m_logBuffer.begin(),
                          m_logBuffer.begin() + (m_logBuffer.size() - m_logMax));
    }

    emit logTextChanged();
}
