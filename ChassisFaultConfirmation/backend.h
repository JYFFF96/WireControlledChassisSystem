#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <QVariantList>
#include <QHash>

class TransportHub;

class Backend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap states READ states NOTIFY statesChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY logTextChanged)
    Q_PROPERTY(QString lastBoardName READ lastBoardName NOTIFY lastBoardNameChanged)
    Q_PROPERTY(int pageIndex READ pageIndex WRITE setPageIndex NOTIFY pageIndexChanged)
    Q_PROPERTY(QVariantList resultModel READ resultModel NOTIFY resultModelChanged)
    Q_PROPERTY(QVariantList detailResultModel READ detailResultModel NOTIFY detailResultModelChanged)
    Q_PROPERTY(QString resultDetailTitle READ resultDetailTitle NOTIFY resultDetailTitleChanged)
    Q_PROPERTY(bool detailMode READ detailMode NOTIFY detailModeChanged)
    Q_PROPERTY(QString committedSet READ committedSet NOTIFY committedSetChanged)

public:
    explicit Backend(QObject* parent = nullptr);

    QVariantMap states() const { return m_states; }
    QString statusText() const { return m_statusText; }
    QString logText() const;
    QString lastBoardName() const { return m_lastBoardName; }
    int pageIndex() const { return m_pageIndex; }
    QVariantList resultModel() const { return m_resultModel; }
    QVariantList detailResultModel() const { return m_detailResultModel; }
    QString resultDetailTitle() const { return m_resultDetailTitle; }
    bool detailMode() const { return m_detailMode; }
    QString committedSet() const { return m_committedSet; }

    void setHub(TransportHub* hub) { m_hub = hub; }
    void setFaultDefinitions(const QVariantList& faults);

    Q_INVOKABLE bool setFaultSilent(const QString& key, bool on);
    Q_INVOKABLE void sendRaw(const QString& frame);
    Q_INVOKABLE void resetAllStates();
    Q_INVOKABLE bool applyIreadFrame(const QString& frame);
    Q_INVOKABLE bool applyStatusFrame(const QString& frame);
    Q_INVOKABLE QString commitSelection();
    Q_INVOKABLE bool onDeviceReportFrame(const QString& frameRaw);
    Q_INVOKABLE void openResultDetail(const QString& pageId);
    Q_INVOKABLE void closeResultDetail();
    Q_INVOKABLE void continueDiagnosis(bool clearSelections = true);
    Q_INVOKABLE void appLog(const QString& line);
    Q_INVOKABLE void clearLog();
    Q_INVOKABLE void setLogMax(int n);

    void setPageIndex(int idx);

public slots:
    void applyStates(const QVariantMap& batch);

signals:
    void statesChanged();
    void statusTextChanged();
    void logTextChanged();
    void lastBoardNameChanged();
    void pageIndexChanged();
    void resultModelChanged();
    void detailResultModelChanged();
    void resultDetailTitleChanged();
    void detailModeChanged();
    void committedSetChanged();

private:
    void loadAll();
    bool setFaultCommon(const QString& key, bool on);
    void updateStatusText();
    void updateLastBoardNameFromFrame(const QString& frame);
    bool parseOneStatusFrame(const QString& frame);
    void applyGroupStateFromDevice(int boardId, int relayIndex, int rs);
    QString rsDescription(int rs) const;

    QString groupKey(int boardId, int relayIndex) const;
    int currentRsOfGroup(int boardId, int relayIndex) const;
    QString activeTextOfGroup(int boardId, int relayIndex, int rs) const;
    QString pageTitleOfGroup(int boardId, int relayIndex) const;
    QString faultTypeFromRs(int rs, int line) const;
    QString faultTypeText(const QString& faultType, bool noChoiceText = false) const;
    QString pointNameFromFaultText(const QString& text) const;
    QString pageTitleById(const QString& pageId) const;
    QStringList orderedPageIds() const;
    QHash<QString, int> parseDeviceRsMap(const QString& frameRaw) const;
    QString buildExpectedRsFrame() const;
    QString normalizeInnerFrame(const QString& frameRaw) const;
    QString buildForwardDiagFrame(const QString& actualFrameRaw) const;
    void forwardDiagResult(const QString& actualFrameRaw);
    void buildResultModel(const QHash<QString, int>& judgeMap);
    void buildDetailResultModel(const QString& pageId);

    QVariantMap m_states;
    TransportHub* m_hub { nullptr };

    QString m_statusText;
    QString m_lastBoardName;

    int m_logMax { 500 };
    QStringList m_logBuffer;
    QVariantList m_faultDefinitions;

    int m_pageIndex { 0 };
    QVariantList m_resultModel;
    QVariantList m_detailResultModel;
    QString m_resultDetailTitle;
    QString m_currentDetailPageId;
    bool m_detailMode { false };
    QHash<QString, int> m_lastJudgeRs;
    QString m_committedSet;
    QString m_lastExpectedFrame;
    QString m_lastActualFrame;
    QHash<QString, int> m_committedRs;
    bool m_waitingReport { false };
};
