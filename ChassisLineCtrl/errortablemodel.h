#pragma once

#include <QAbstractTableModel>
#include <QList>
#include <QString>
#include <QBrush>
#include <QFile>
#include <QTextStream>
#include "common.h"


class ErrorTableModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    explicit ErrorTableModel(QObject *parent = nullptr);

    enum Column
    {
        ColIndex = 0,
        ColSignalName,
        ColSignalDesc,
        ColIsFault,
        ColSignalValue,
        ColValueDesc,
        ColCount
    };

    enum FilterMode
    {
        ShowAll = 0,       // 全部显示
        ShowFaultOnly,     // 仅显示故障
        ShowNormalOnly     // 仅显示非故障
    };

public:
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

public:
    void appendRow(const ErrorRow &row);
    void clear();

    void setMaxRows(int maxRows);
    int maxRows() const;

    void setFilterMode(FilterMode mode);
    FilterMode filterMode() const;

    bool exportToCsv(const QString &filePath) const;

private:
    void rebuildVisibleIndexes();
    bool matchFilter(const ErrorRow &row) const;
    static QString csvEscape(const QString &text);

private:
    QList<ErrorRow> m_allRows;         // 所有数据
    QList<int> m_visibleIndexes;       // 当前显示的是 m_allRows 中哪些行
    int m_maxRows = 500;
    FilterMode m_filterMode = ShowAll;
};
