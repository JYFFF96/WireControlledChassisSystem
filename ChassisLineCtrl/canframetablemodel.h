#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <QTimer>
#include <QString>
#include "common.h"

class CanFrameTableModel : public QAbstractTableModel
{
    Q_OBJECT
public:
    enum Column
    {
        ColIndex = 0,
        ColName,
        ColFrameId,
        ColFrameType,
        ColFrameFormat,
        ColRawData,
        ColParsedData,
        ColCount
    };

    explicit CanFrameTableModel(QObject *parent = nullptr);
    ~CanFrameTableModel() override = default;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    // 外部高频调用：只进缓冲，不直接刷新界面
    void appendFrame(const CanFrameItem &item);

    // 手动立即刷新一次
    void flushPending();

    void clear();

    void setRefreshEnabled(bool enabled);
    bool refreshEnabled() const;

    void setParseEnabled(bool enabled);
    bool parseEnabled() const;

    bool saveToCsv(const QString &filePath) const;

    void setMaxRows(int maxRows);
    int maxRows() const;

    void setBatchInterval(int ms);
    int batchInterval() const;

private slots:
    void onFlushTimeout();

private:
    void trimOverflowIfNeeded(int incomingCount);

private:
    QVector<CanFrameItem> m_items;       // 当前界面显示的数据
    QVector<CanFrameItem> m_pendingItems; // 待批量插入的数据

    QTimer m_flushTimer;

    bool m_refreshEnabled = true;
    bool m_parseEnabled = true;

    int m_maxRows = 100000;       // 界面最多显示10万行
    int m_batchIntervalMs = 50;   // 50ms批量刷新一次
    qint64 m_globalIndex = 0;     // 全局递增序号
};
