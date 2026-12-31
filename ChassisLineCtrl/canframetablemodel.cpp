#include "canframetablemodel.h"

#include <QFile>
#include <QTextStream>
#include <QStringConverter>
#include <algorithm>

CanFrameTableModel::CanFrameTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    m_items.reserve(m_maxRows);
    m_pendingItems.reserve(4096);

    m_flushTimer.setInterval(m_batchIntervalMs);
    connect(&m_flushTimer, &QTimer::timeout,
            this, &CanFrameTableModel::onFlushTimeout);
    m_flushTimer.start();
}

int CanFrameTableModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_items.size();
}

int CanFrameTableModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return ColCount;
}

QVariant CanFrameTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return {};

    if (index.row() < 0 || index.row() >= m_items.size())
        return {};

    const CanFrameItem &item = m_items.at(index.row());

    if (role == Qt::DisplayRole)
    {
        switch (index.column())
        {
        case ColIndex:       return index.row() + 1;
        case ColName:        return item.direction;
        case ColFrameId:     return item.frameId;
        case ColFrameType:   return item.frameType;
        case ColFrameFormat: return item.frameFormat;
        case ColRawData:     return item.rawData;
        case ColParsedData:  return m_parseEnabled ? item.parsedData : QString();
        default:             return {};
        }
    }

    return {};
}

QVariant CanFrameTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};

    if (orientation == Qt::Horizontal)
    {
        switch (section)
        {
        case ColIndex:       return QStringLiteral("序号");
        case ColName:        return QStringLiteral("传输方向");
        case ColFrameId:     return QStringLiteral("帧ID");
        case ColFrameType:   return QStringLiteral("帧类型");
        case ColFrameFormat: return QStringLiteral("帧格式");
        case ColRawData:     return QStringLiteral("原始数据");
        case ColParsedData:  return QStringLiteral("数据解析");
        default:             return {};
        }
    }

    return section + 1;
}

void CanFrameTableModel::appendFrame(const CanFrameItem &item)
{
    if (!m_refreshEnabled)
        return;

    CanFrameItem copy = item;
    copy.index = ++m_globalIndex;
    m_pendingItems.append(std::move(copy));

    // 防止极端情况下 pending 无限涨
    if (m_pendingItems.size() >= 5000)
        flushPending();
}

void CanFrameTableModel::flushPending()
{
    if (!m_refreshEnabled || m_pendingItems.isEmpty())
        return;

    const int incomingCount = m_pendingItems.size();

    // 先腾空间：如果超过上限，批量删除前面的旧数据
    trimOverflowIfNeeded(incomingCount);

    if (m_pendingItems.isEmpty())
        return;

    const int beginRow = m_items.size();
    const int endRow = beginRow + m_pendingItems.size() - 1;

    beginInsertRows(QModelIndex(), beginRow, endRow);
    m_items += m_pendingItems;
    endInsertRows();

    m_pendingItems.clear();
}

void CanFrameTableModel::trimOverflowIfNeeded(int incomingCount)
{
    if (incomingCount <= 0)
        return;

    int overflow = (m_items.size() + incomingCount) - m_maxRows;
    if (overflow <= 0)
        return;

    overflow = std::min(overflow, static_cast<int>(m_items.size()));
    if (overflow <= 0)
        return;

    beginRemoveRows(QModelIndex(), 0, overflow - 1);
    m_items.erase(m_items.begin(), m_items.begin() + overflow);
    endRemoveRows();
}

void CanFrameTableModel::onFlushTimeout()
{
    flushPending();
}

void CanFrameTableModel::clear()
{
    m_pendingItems.clear();

    beginResetModel();
    m_items.clear();
    endResetModel();
}

void CanFrameTableModel::setRefreshEnabled(bool enabled)
{
    m_refreshEnabled = enabled;
}

bool CanFrameTableModel::refreshEnabled() const
{
    return m_refreshEnabled;
}

void CanFrameTableModel::setParseEnabled(bool enabled)
{
    if (m_parseEnabled == enabled)
        return;

    m_parseEnabled = enabled;

    if (!m_items.isEmpty())
    {
        emit dataChanged(index(0, ColParsedData),
                         index(m_items.size() - 1, ColParsedData),
                         {Qt::DisplayRole});
    }
}

bool CanFrameTableModel::parseEnabled() const
{
    return m_parseEnabled;
}

void CanFrameTableModel::setMaxRows(int maxRows)
{
    if (maxRows <= 0)
        return;

    m_maxRows = maxRows;

    if (m_items.size() > m_maxRows)
    {
        const int removeCount = m_items.size() - m_maxRows;
        beginRemoveRows(QModelIndex(), 0, removeCount - 1);
        m_items.erase(m_items.begin(), m_items.begin() + removeCount);
        endRemoveRows();
    }

    m_items.reserve(m_maxRows);
}

int CanFrameTableModel::maxRows() const
{
    return m_maxRows;
}

void CanFrameTableModel::setBatchInterval(int ms)
{
    if (ms < 10)
        ms = 10;

    m_batchIntervalMs = ms;
    m_flushTimer.setInterval(m_batchIntervalMs);
}

int CanFrameTableModel::batchInterval() const
{
    return m_batchIntervalMs;
}

bool CanFrameTableModel::saveToCsv(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    auto escapeCsv = [](QString s) {
        s.replace("\"", "\"\"");
        return QString("\"%1\"").arg(s);
    };

    out << "序号,传输方向,帧ID,帧类型,帧格式,原始数据,数据解析\n";

    for (const auto &item : m_items)
    {
        out << item.index << ","
            << escapeCsv(item.direction) << ","
            << escapeCsv(item.frameId) << ","
            << escapeCsv(item.frameType) << ","
            << escapeCsv(item.frameFormat) << ","
            << escapeCsv(item.rawData) << ","
            << escapeCsv(m_parseEnabled ? item.parsedData : QString())
            << "\n";
    }

    return true;
}
