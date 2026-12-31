#include "backend.h"
#include "transporthub.h"

#include <QDateTime>
#include <QDebug>
#include <QRegularExpression>
#include <QSet>
#include <QMap>
#include <QHash>
#include <algorithm>

Backend::Backend(QObject* parent)
    : QObject(parent)
{
    // 故障开关状态只保存在内存中，不再写入 ini。
    // 每次启动程序时，m_states 为空，QML 中所有开关默认显示为关闭。
    loadAll();
    updateStatusText();
}

void Backend::loadAll()
{
    // 不再从本地配置读取故障状态，确保每次启动所有开关都是关闭状态。
    m_states.clear();
    emit statesChanged();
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
        emit statesChanged();
        updateStatusText();
    }
}


bool Backend::applyIreadFrame(const QString& frame)
{
    // 点击“提交”后，只把下一帧 IREAD 返回内容当作故障板状态报文解析，
    // 用它和提交瞬间锁定的界面勾选状态做对比。
    if (m_waitingReport) {
        return onDeviceReportFrame(frame);
    }
    return applyStatusFrame(frame);
}

void Backend::setFaultDefinitions(const QVariantList& faults)
{
    m_faultDefinitions = faults;
}

bool Backend::applyStatusFrame(const QString& frame)
{
    QString text = frame.trimmed();
    if (text.isEmpty()) {
        return false;
    }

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

    // if (!parsedAny) {
    //     appLog(QStringLiteral("[解析] 未识别状态报文: %1").arg(frame.trimmed()));
    // }

    return parsedAny;
}

bool Backend::parseOneStatusFrame(const QString& frame)
{
    // 支持：ID:3;T:2;RS:0,0,0,0,1;
    // 也支持单组回显：ID:3;R:2;RS:4;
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

    const QRegularExpression simpleRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*RS\s*:\s*([0-9,\s]+)\s*;?)"));
    m = simpleRe.match(frame);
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

    // 先关闭当前 ID + R 组内所有故障。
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
    case 0:
        break;
    case 1:
        turnOn(1, QStringLiteral("open"));
        break;
    case 2:
        turnOn(2, QStringLiteral("open"));
        break;
    case 3:
        turnOn(1, QStringLiteral("open"));
        turnOn(2, QStringLiteral("open"));
        break;
    case 4:
        turnOn(1, QStringLiteral("short"));
        turnOn(2, QStringLiteral("short"));
        break;
    case 5:
        turnOn(1, QStringLiteral("loose"));
        break;
    case 6:
        turnOn(2, QStringLiteral("loose"));
        break;
    case 7:
        turnOn(1, QStringLiteral("loose"));
        turnOn(2, QStringLiteral("loose"));
        break;
    case 8:
        turnOn(1, QStringLiteral("loose"));
        turnOn(2, QStringLiteral("open"));
        break;
    case 9:
        turnOn(1, QStringLiteral("open"));
        turnOn(2, QStringLiteral("loose"));
        break;
    default:
        // appLog(QStringLiteral("[解析] 未知RS编码，ID=%1 R=%2 RS=%3").arg(boardId).arg(relayIndex).arg(rs));
        break;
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

    // appLog(QStringLiteral("[解析] ID=%1 R=%2 RS=%3，界面状态=%4")
    //        .arg(boardId)
    //        .arg(relayIndex)
    //        .arg(rs)
    //        .arg(rsDescription(rs)));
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

// ================= ChassisFaultConfirmation: submit / compare / result =================

void Backend::setPageIndex(int idx)
{
    idx = (idx <= 0) ? 0 : 1;
    if (m_pageIndex == idx) {
        return;
    }
    m_pageIndex = idx;
    emit pageIndexChanged();
}

QString Backend::groupKey(int boardId, int relayIndex) const
{
    return QStringLiteral("%1_%2").arg(boardId).arg(relayIndex);
}

int Backend::currentRsOfGroup(int boardId, int relayIndex) const
{
    auto activeType = [&](int line) -> QString {
        for (const QVariant& v : m_faultDefinitions) {
            const QVariantMap f = v.toMap();
            if (f.value(QStringLiteral("boardId")).toString().toInt() != boardId) continue;
            if (f.value(QStringLiteral("relayIndex")).toString().toInt() != relayIndex) continue;
            if (f.value(QStringLiteral("line")).toString().toInt() != line) continue;
            const QString key = f.value(QStringLiteral("key")).toString();
            if (m_states.value(key, false).toBool()) {
                return f.value(QStringLiteral("faultType")).toString();
            }
        }
        return QString();
    };

    const QString l1 = activeType(1);
    const QString l2 = activeType(2);

    if (l1.isEmpty() && l2.isEmpty()) return 0;
    if (l1 == QStringLiteral("short") && l2 == QStringLiteral("short")) return 4;
    if (l1 == QStringLiteral("open")  && l2 == QStringLiteral("open"))  return 3;
    if (l1 == QStringLiteral("loose") && l2 == QStringLiteral("loose")) return 7;
    if (l1 == QStringLiteral("loose") && l2 == QStringLiteral("open"))  return 8;
    if (l1 == QStringLiteral("open")  && l2 == QStringLiteral("loose")) return 9;
    if (l1 == QStringLiteral("open"))  return 1;
    if (l2 == QStringLiteral("open"))  return 2;
    if (l1 == QStringLiteral("loose")) return 5;
    if (l2 == QStringLiteral("loose")) return 6;
    return 0;
}

QString Backend::activeTextOfGroup(int boardId, int relayIndex, int rs) const
{
    if (rs == 0) {
        return QStringLiteral("未设置");
    }

    QStringList names;
    auto collect = [&](int line, const QString& type) {
        for (const QVariant& v : m_faultDefinitions) {
            const QVariantMap f = v.toMap();
            if (f.value(QStringLiteral("boardId")).toString().toInt() != boardId) continue;
            if (f.value(QStringLiteral("relayIndex")).toString().toInt() != relayIndex) continue;
            if (f.value(QStringLiteral("line")).toString().toInt() != line) continue;
            if (f.value(QStringLiteral("faultType")).toString() != type) continue;
            const QString text = f.value(QStringLiteral("text")).toString();
            if (!text.isEmpty() && !names.contains(text)) {
                names << text;
            }
        }
    };

    switch (rs) {
    case 1: collect(1, QStringLiteral("open")); break;
    case 2: collect(2, QStringLiteral("open")); break;
    case 3: collect(1, QStringLiteral("open")); collect(2, QStringLiteral("open")); break;
    case 4: collect(1, QStringLiteral("short")); collect(2, QStringLiteral("short")); break;
    case 5: collect(1, QStringLiteral("loose")); break;
    case 6: collect(2, QStringLiteral("loose")); break;
    case 7: collect(1, QStringLiteral("loose")); collect(2, QStringLiteral("loose")); break;
    case 8: collect(1, QStringLiteral("loose")); collect(2, QStringLiteral("open")); break;
    case 9: collect(1, QStringLiteral("open")); collect(2, QStringLiteral("loose")); break;
    default: break;
    }

    if (!names.isEmpty()) {
        return names.join(QStringLiteral(" + "));
    }
    return rsDescription(rs);
}

QString Backend::pageTitleOfGroup(int boardId, int relayIndex) const
{
    for (const QVariant& v : m_faultDefinitions) {
        const QVariantMap f = v.toMap();
        if (f.value(QStringLiteral("boardId")).toString().toInt() == boardId
                && f.value(QStringLiteral("relayIndex")).toString().toInt() == relayIndex) {
            const QString title = f.value(QStringLiteral("pageTitle")).toString();
            if (!title.isEmpty()) return title;
            return f.value(QStringLiteral("pageId")).toString();
        }
    }
    return QStringLiteral("ID%1 R%2").arg(boardId).arg(relayIndex);
}

QString Backend::faultTypeFromRs(int rs, int line) const
{
    if (line == 1) {
        switch (rs) {
        case 1: return QStringLiteral("open");
        case 3: return QStringLiteral("open");
        case 4: return QStringLiteral("short");
        case 5: return QStringLiteral("loose");
        case 7: return QStringLiteral("loose");
        case 8: return QStringLiteral("loose");
        case 9: return QStringLiteral("open");
        default: return QString();
        }
    }

    if (line == 2) {
        switch (rs) {
        case 2: return QStringLiteral("open");
        case 3: return QStringLiteral("open");
        case 4: return QStringLiteral("short");
        case 6: return QStringLiteral("loose");
        case 7: return QStringLiteral("loose");
        case 8: return QStringLiteral("open");
        case 9: return QStringLiteral("loose");
        default: return QString();
        }
    }

    return QString();
}

QString Backend::faultTypeText(const QString& faultType, bool noChoiceText) const
{
    if (faultType == QStringLiteral("short")) return QStringLiteral("短路");
    if (faultType == QStringLiteral("open"))  return QStringLiteral("断路");
    if (faultType == QStringLiteral("loose")) return QStringLiteral("虚接");
    return noChoiceText ? QStringLiteral("未选择") : QStringLiteral("未设置");
}

QString Backend::pointNameFromFaultText(const QString& text) const
{
    QString ret = text.trimmed();
    const QStringList suffixes = {
        QStringLiteral("-短路"), QStringLiteral("-断路"), QStringLiteral("-虚接"),
        QStringLiteral("－短路"), QStringLiteral("－断路"), QStringLiteral("－虚接")
    };
    for (const QString& suffix : suffixes) {
        if (ret.endsWith(suffix)) {
            ret.chop(suffix.size());
            break;
        }
    }
    return ret.trimmed();
}

QString Backend::pageTitleById(const QString& pageId) const
{
    for (const QVariant& v : m_faultDefinitions) {
        const QVariantMap f = v.toMap();
        if (f.value(QStringLiteral("pageId")).toString() == pageId) {
            const QString title = f.value(QStringLiteral("pageTitle")).toString();
            if (!title.isEmpty()) return title;
        }
    }
    return pageId;
}

QStringList Backend::orderedPageIds() const
{
    const QStringList preferred = {
        QStringLiteral("vcu"), QStringLiteral("bms"), QStringLiteral("mcu"),
        QStringLiteral("ehb"), QStringLiteral("swb")
    };

    QSet<QString> exists;
    for (const QVariant& v : m_faultDefinitions) {
        const QString pageId = v.toMap().value(QStringLiteral("pageId")).toString();
        if (!pageId.isEmpty()) exists.insert(pageId);
    }

    QStringList ret;
    for (const QString& id : preferred) {
        if (exists.contains(id)) ret << id;
    }
    for (const QString& id : exists) {
        if (!ret.contains(id)) ret << id;
    }
    return ret;
}

QHash<QString, int> Backend::parseDeviceRsMap(const QString& frameRaw) const
{
    QHash<QString, int> ret;
    QString text = frameRaw.trimmed();
    text.remove(QLatin1Char('#'));
    text.remove(QLatin1Char('%'));

    const QStringList parts = text.split(QLatin1Char('$'), Qt::SkipEmptyParts);
    const QRegularExpression listRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*R\s*:\s*([0-9,\s]+)\s*;\s*RS\s*:\s*([0-9,\s]+)\s*;?)"));
    const QRegularExpression statusRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*T\s*:\s*(\d+)\s*;\s*RS\s*:\s*([0-9,\s]+)\s*;?)"));
    const QRegularExpression simpleRe(QStringLiteral(R"(ID\s*:\s*(\d+)\s*;\s*RS\s*:\s*([0-9,\s]+)\s*;?)"));

    for (QString part : parts) {
        part = part.trimmed();
        QRegularExpressionMatch m = listRe.match(part);
        if (m.hasMatch()) {
            const int id = m.captured(1).toInt();
            const QStringList rList = m.captured(2).split(QLatin1Char(','), Qt::SkipEmptyParts);
            const QStringList rsList = m.captured(3).split(QLatin1Char(','), Qt::SkipEmptyParts);
            const int n = qMin(rList.size(), rsList.size());
            for (int i = 0; i < n; ++i) {
                ret.insert(groupKey(id, rList.at(i).trimmed().toInt()), rsList.at(i).trimmed().toInt());
            }
            continue;
        }

        m = statusRe.match(part);
        if (m.hasMatch()) {
            const int id = m.captured(1).toInt();
            const QStringList rsList = m.captured(3).split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (int i = 0; i < rsList.size(); ++i) {
                ret.insert(groupKey(id, i + 1), rsList.at(i).trimmed().toInt());
            }
            continue;
        }

        m = simpleRe.match(part);
        if (m.hasMatch()) {
            const int id = m.captured(1).toInt();
            const QStringList rsList = m.captured(2).split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (int i = 0; i < rsList.size(); ++i) {
                ret.insert(groupKey(id, i + 1), rsList.at(i).trimmed().toInt());
            }
        }
    }
    return ret;
}


QString Backend::buildExpectedRsFrame() const
{
    // 预期报文：由“提交瞬间”的界面勾选状态生成。
    // 格式保持和故障板状态报文一致，便于故障设置软件复用原有 ID/RS 解析逻辑。
    QHash<int, int> boardRelayCount;

    // 根据当前 AppConfig.xml 中出现的 boardId/relayIndex 自动统计。
    for (const QVariant& v : m_faultDefinitions) {
        const QVariantMap f = v.toMap();
        const int id = f.value(QStringLiteral("boardId")).toString().toInt();
        const int r  = f.value(QStringLiteral("relayIndex")).toString().toInt();
        if (id <= 0 || r <= 0) continue;
        boardRelayCount[id] = qMax(boardRelayCount.value(id, 0), r);
    }

    // 和当前故障板协议保持一致：ID3/ID4 有 5 路，ID5/ID6/ID7 有 4 路。
    // 即使某一路当前配置中没有故障点，也补 0，保证报文结构稳定。
    boardRelayCount[3] = qMax(boardRelayCount.value(3, 0), 5);
    boardRelayCount[4] = qMax(boardRelayCount.value(4, 0), 5);
    boardRelayCount[5] = qMax(boardRelayCount.value(5, 0), 4);
    boardRelayCount[6] = qMax(boardRelayCount.value(6, 0), 4);
    boardRelayCount[7] = qMax(boardRelayCount.value(7, 0), 4);

    const QList<int> orderedBoards = {3, 4, 5, 6, 7};
    QStringList boardFrames;

    for (const int id : orderedBoards) {
        const int relayCount = boardRelayCount.value(id, 0);
        if (relayCount <= 0) continue;

        QStringList rsList;
        for (int r = 1; r <= relayCount; ++r) {
            rsList << QString::number(m_committedRs.value(groupKey(id, r), 0));
        }

        boardFrames << QStringLiteral("ID:%1;RS:%2;")
                       .arg(id)
                       .arg(rsList.join(QLatin1Char(',')));
    }

    return QStringLiteral("#%1%").arg(boardFrames.join(QLatin1Char('$')));
}

QString Backend::normalizeInnerFrame(const QString& frameRaw) const
{
    QString s = frameRaw.trimmed();
    if (s.startsWith(QLatin1Char('#'))) s.remove(0, 1);
    if (s.endsWith(QLatin1Char('%'))) s.chop(1);
    return s.trimmed();
}

QString Backend::buildForwardDiagFrame(const QString& actualFrameRaw) const
{
    // 发送给故障设置软件的诊断结果包：E=Expected 预期报文，A=Actual 实际报文。
    // 外层只有一个 # 和一个 %，避免故障板/上位机按帧截断时被内层 #/% 干扰。
    const QString e = normalizeInnerFrame(m_lastExpectedFrame);
    const QString a = normalizeInnerFrame(actualFrameRaw);
    return QStringLiteral("DIAG;E:%1;A:%2;").arg(e, a);
}

void Backend::forwardDiagResult(const QString& actualFrameRaw)
{
    const QString frame = buildForwardDiagFrame(actualFrameRaw);
    if (!frame.isEmpty()) {
        sendRaw(frame);
    }
}

QString Backend::commitSelection()
{
    m_committedRs.clear();

    QSet<QString> seen;
    for (const QVariant& v : m_faultDefinitions) {
        const QVariantMap f = v.toMap();
        const int id = f.value(QStringLiteral("boardId")).toString().toInt();
        const int r = f.value(QStringLiteral("relayIndex")).toString().toInt();
        if (id <= 0 || r <= 0) continue;

        const QString g = groupKey(id, r);
        if (seen.contains(g)) continue;
        seen.insert(g);

        const int rs = currentRsOfGroup(id, r);
        // 0 也保存，后面生成完整的“预期报文”时需要补齐每一路。
        m_committedRs.insert(g, rs);
    }

    m_resultModel.clear();
    m_detailResultModel.clear();
    m_lastJudgeRs.clear();
    m_detailMode = false;
    m_currentDetailPageId.clear();
    m_resultDetailTitle.clear();
    emit resultModelChanged();
    emit detailResultModelChanged();
    emit detailModeChanged();
    emit resultDetailTitleChanged();

    m_waitingReport = true;
    m_lastExpectedFrame = buildExpectedRsFrame();
    m_lastActualFrame.clear();
    m_committedSet = m_lastExpectedFrame;
    emit committedSetChanged();

    sendRaw(QStringLiteral("#IREAD;%"));
    return QStringLiteral("#IREAD;%");
}
void Backend::buildDetailResultModel(const QString& pageId)
{
    QVariantList rows;
    QSet<QString> seen;

    for (const QVariant& v : m_faultDefinitions) {
        const QVariantMap f = v.toMap();
        if (f.value(QStringLiteral("pageId")).toString() != pageId) continue;

        const int id = f.value(QStringLiteral("boardId")).toString().toInt();
        const int r = f.value(QStringLiteral("relayIndex")).toString().toInt();
        const int line = f.value(QStringLiteral("line")).toString().toInt();
        if (id <= 0 || r <= 0 || line <= 0) continue;

        const QString point = pointNameFromFaultText(f.value(QStringLiteral("text")).toString());
        const QString unique = QStringLiteral("%1|%2|%3|%4").arg(pageId).arg(id).arg(r).arg(line);
        if (seen.contains(unique)) continue;
        seen.insert(unique);

        const QString g = groupKey(id, r);
        // 故障类型：故障板返回报文解析得到的实际状态。
        // 故障诊断：提交瞬间界面勾选的期望状态。
        const QString reportType = faultTypeFromRs(m_lastJudgeRs.value(g, 0), line);
        const QString selectedType = faultTypeFromRs(m_committedRs.value(g, 0), line);

        QVariantMap row;
        row.insert(QStringLiteral("pointText"), point);
        row.insert(QStringLiteral("setTypeText"), faultTypeText(reportType, false));
        row.insert(QStringLiteral("judgeTypeText"), faultTypeText(selectedType, true));
        row.insert(QStringLiteral("ok"), reportType == selectedType);
        rows.append(row);
    }

    m_detailResultModel = rows;
    emit detailResultModelChanged();
}

void Backend::buildResultModel(const QHash<QString, int>& judgeMap)
{
    m_lastJudgeRs = judgeMap;

    QVariantList rows;
    const QStringList pageIds = orderedPageIds();
    for (const QString& pageId : pageIds) {
        bool ok = true;
        bool hasAnyPoint = false;
        QSet<QString> seen;

        for (const QVariant& v : m_faultDefinitions) {
            const QVariantMap f = v.toMap();
            if (f.value(QStringLiteral("pageId")).toString() != pageId) continue;

            const int id = f.value(QStringLiteral("boardId")).toString().toInt();
            const int r = f.value(QStringLiteral("relayIndex")).toString().toInt();
            const int line = f.value(QStringLiteral("line")).toString().toInt();
            if (id <= 0 || r <= 0 || line <= 0) continue;

            const QString unique = QStringLiteral("%1|%2|%3|%4").arg(pageId).arg(id).arg(r).arg(line);
            if (seen.contains(unique)) continue;
            seen.insert(unique);
            hasAnyPoint = true;

            const QString g = groupKey(id, r);
            const QString setType = faultTypeFromRs(m_committedRs.value(g, 0), line);
            const QString judgeType = faultTypeFromRs(judgeMap.value(g, 0), line);
            if (setType != judgeType) ok = false;
        }

        QVariantMap row;
        row.insert(QStringLiteral("pageId"), pageId);
        row.insert(QStringLiteral("sysText"), pageTitleById(pageId));
        row.insert(QStringLiteral("ok"), ok && hasAnyPoint);
        rows.append(row);
    }

    m_resultModel = rows;
    emit resultModelChanged();
}

void Backend::openResultDetail(const QString& pageId)
{
    m_currentDetailPageId = pageId;
    m_resultDetailTitle = pageTitleById(pageId);
    buildDetailResultModel(pageId);

    if (!m_detailMode) {
        m_detailMode = true;
        emit detailModeChanged();
    }
    emit resultDetailTitleChanged();
}

void Backend::closeResultDetail()
{
    if (!m_detailMode) return;
    m_detailMode = false;
    emit detailModeChanged();
}

bool Backend::onDeviceReportFrame(const QString& frameRaw)
{
    const QHash<QString, int> judgeMap = parseDeviceRsMap(frameRaw);
    if (judgeMap.isEmpty()) {
        m_waitingReport = false;
        return false;
    }

    m_waitingReport = false;
    m_lastActualFrame = frameRaw.trimmed();
    buildResultModel(judgeMap);
    closeResultDetail();
    setPageIndex(1);

    bool allCorrect = true;
    for (const QVariant& rowValue : m_resultModel) {
        const QVariantMap row = rowValue.toMap();
        if (!row.value(QStringLiteral("ok")).toBool()) {
            allCorrect = false;
            break;
        }
    }

    appLog(allCorrect ? QStringLiteral("故障诊断正确")
                      : QStringLiteral("故障诊断错误"));

    // 将“预期报文 + 实际报文”通过故障板透明转发给故障设置软件。
    forwardDiagResult(frameRaw);
    return true;
}
void Backend::continueDiagnosis(bool clearSelections)
{
    m_resultModel.clear();
    m_detailResultModel.clear();
    m_lastJudgeRs.clear();
    m_resultDetailTitle.clear();
    m_currentDetailPageId.clear();
    m_detailMode = false;
    emit resultModelChanged();
    emit detailResultModelChanged();
    emit resultDetailTitleChanged();
    emit detailModeChanged();
    m_committedSet.clear();
    m_lastExpectedFrame.clear();
    m_lastActualFrame.clear();
    m_committedRs.clear();
    m_waitingReport = false;
    emit committedSetChanged();
    if (clearSelections) {
        resetAllStates();
    }
    setPageIndex(0);
}
