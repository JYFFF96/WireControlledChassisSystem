#include "ErrorTableModel.h"

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QStringConverter>
#endif

ErrorTableModel::ErrorTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int ErrorTableModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_visibleIndexes.count();
}

int ErrorTableModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return ColCount;
}

QVariant ErrorTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();

    if (index.row() < 0 || index.row() >= m_visibleIndexes.size())
        return QVariant();

    const int sourceRow = m_visibleIndexes.at(index.row());
    if (sourceRow < 0 || sourceRow >= m_allRows.size())
        return QVariant();

    const ErrorRow &row = m_allRows.at(sourceRow);

    if (role == Qt::DisplayRole)
    {
        switch (index.column())
        {
        case ColIndex:
            return index.row() + 1;
        case ColSignalName:
            return row.signalName;
        case ColSignalDesc:
            return row.signalDesc;
        case ColIsFault:
            return row.isFault ? QStringLiteral("是") : QStringLiteral("否");
        case ColSignalValue:
            return row.signalValue;
        case ColValueDesc:
            return row.valueDesc;
        default:
            return QVariant();
        }
    }
    else if (role == Qt::TextAlignmentRole)
    {
        if (index.column() == ColIndex || index.column() == ColIsFault)
            return QVariant::fromValue(Qt::AlignCenter);

        return QVariant::fromValue(Qt::AlignVCenter | Qt::AlignLeft);
    }
    else if (role == Qt::ForegroundRole)
    {
        // 仅“是否故障”这一列在值为“是”时显示红色
        if (index.column() == ColIsFault && row.isFault)
        {
            return QBrush(Qt::red);
        }
    }

    return QVariant();
}

QVariant ErrorTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return QVariant();

    if (orientation == Qt::Horizontal)
    {
        switch (section)
        {
        case ColIndex:
            return QStringLiteral("序号");
        case ColSignalName:
            return QStringLiteral("信号名称");
        case ColSignalDesc:
            return QStringLiteral("信号描述");
        case ColIsFault:
            return QStringLiteral("是否故障");
        case ColSignalValue:
            return QStringLiteral("信号值");
        case ColValueDesc:
            return QStringLiteral("信号值描述");
        default:
            return QVariant();
        }
    }
    else
    {
        return section + 1;
    }
}

void ErrorTableModel::appendRow(const ErrorRow &row)
{
    if (m_filterMode == ShowFaultOnly && !row.isFault)
        return;

    if (m_filterMode == ShowNormalOnly && row.isFault)
        return;

    m_allRows.append(row);

    // 超过最大行数时，删除最旧数据
    while (m_maxRows > 0 && m_allRows.size() > m_maxRows)
    {
        m_allRows.removeFirst();
    }

    beginResetModel();
    rebuildVisibleIndexes();
    endResetModel();
}

void ErrorTableModel::clear()
{
    beginResetModel();
    m_allRows.clear();
    m_visibleIndexes.clear();
    endResetModel();
}

void ErrorTableModel::setMaxRows(int maxRows)
{
    m_maxRows = maxRows;

    if (m_maxRows > 0)
    {
        while (m_allRows.size() > m_maxRows)
        {
            m_allRows.removeFirst();
        }
    }

    beginResetModel();
    rebuildVisibleIndexes();
    endResetModel();
}

int ErrorTableModel::maxRows() const
{
    return m_maxRows;
}

void ErrorTableModel::setFilterMode(FilterMode mode)
{
    if (m_filterMode == mode)
        return;

    beginResetModel();
    m_filterMode = mode;
    rebuildVisibleIndexes();
    endResetModel();
}

ErrorTableModel::FilterMode ErrorTableModel::filterMode() const
{
    return m_filterMode;
}

bool ErrorTableModel::exportToCsv(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return false;

    QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#else
    out.setEncoding(QStringConverter::Utf8);
#endif

    out << "\xEF\xBB\xBF";

    out << "序号,信号名称,信号描述,是否故障,信号值,信号值描述\n";

    for (int i = 0; i < m_visibleIndexes.size(); ++i)
    {
        const int sourceRow = m_visibleIndexes.at(i);
        const ErrorRow &row = m_allRows.at(sourceRow);

        out << csvEscape(QString::number(i + 1)) << ","
            << csvEscape(row.signalName) << ","
            << csvEscape(row.signalDesc) << ","
            << csvEscape(row.isFault ? QStringLiteral("是") : QStringLiteral("否")) << ","
            << csvEscape(row.signalValue) << ","
            << csvEscape(row.valueDesc) << "\n";
    }

    file.close();
    return true;
}

void ErrorTableModel::rebuildVisibleIndexes()
{
    m_visibleIndexes.clear();

    for (int i = 0; i < m_allRows.size(); ++i)
    {
        if (matchFilter(m_allRows.at(i)))
        {
            m_visibleIndexes.append(i);
        }
    }
}

bool ErrorTableModel::matchFilter(const ErrorRow &row) const
{
    switch (m_filterMode)
    {
    case ShowAll:
        return true;
    case ShowFaultOnly:
        return row.isFault;
    case ShowNormalOnly:
        return !row.isFault;
    default:
        return true;
    }
}

QString ErrorTableModel::csvEscape(const QString &text)
{
    QString s = text;
    s.replace("\"", "\"\"");
    return "\"" + s + "\"";
}
