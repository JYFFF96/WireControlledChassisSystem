#pragma once
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QHostAddress>
#include <QList>
#include <QHash>

class WifiManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList hostIPv4List READ hostIPv4List NOTIFY hostListChanged)
    Q_PROPERTY(QString     bindAddress  READ bindAddress  WRITE setBindAddress NOTIFY bindAddressChanged)
    Q_PROPERTY(bool        listening    READ listening    NOTIFY listeningChanged)
    Q_PROPERTY(bool        hasClient    READ hasClient    NOTIFY clientsChanged)

    // 客户端选择（下拉框）
    Q_PROPERTY(QStringList clientList   READ clientList   NOTIFY clientsChanged)
    Q_PROPERTY(int         activeClient READ activeClient WRITE setActiveClient NOTIFY activeClientChanged)

    // ====== 新增：名称列表（与 clientList 顺序一致，只显示 name） ======
    Q_PROPERTY(QStringList nameList     READ nameList     NOTIFY namesChanged)

public:
    explicit WifiManager(QObject *parent = nullptr);

    // 基础属性
    QStringList hostIPv4List() const { return m_hostIPv4List; }
    QString     bindAddress()  const { return m_bindAddress; }
    void        setBindAddress(const QString &addr);

    bool listening() const { return m_server && m_server->isListening(); }

    // 业务接口
    Q_INVOKABLE bool startListening(quint16 port);
    Q_INVOKABLE void stopListening();

    // 客户端
    bool hasClient() const { return !m_clients.isEmpty(); }
    QStringList clientList() const;
    int  activeClient() const { return m_activeIndex; }
    void setActiveClient(int idx);

    // 发送
    Q_INVOKABLE qint64 sendToAll(const QByteArray &data);
    Q_INVOKABLE qint64 sendTo(int index, const QByteArray &data);

    // 根据 activeClient 自动路由（-1 群发，>=0 单发）
    Q_INVOKABLE qint64 sendText(const QString &s);
    Q_INVOKABLE qint64 sendTextTo(int index, const QString &s) { return sendTo(index, s.toUtf8()); }

    Q_INVOKABLE int indexForIp(const QString& ip) const;

    // ====== 新增：名称相关 API（不影响原逻辑） ======
    QStringList nameList() const;                          // 与 clientList 对齐
    Q_INVOKABLE QString nameForIp(const QString& ip) const; // 未命名则返回 ip 本身
    Q_INVOKABLE void    setNameForIp(const QString& ip, const QString& name);
    Q_INVOKABLE bool    renameClient(int index, const QString& name); // 按当前在线下标改名

signals:
    void hostListChanged();
    void bindAddressChanged();
    void listeningChanged(bool b);
    void clientsChanged();
    void activeClientChanged();
    void newClientConnected(const QString &peer);

    void dataReceived(const QByteArray &data);
    void frameDecoded(const QByteArray &frame);
    void frameDecodedWithIp(const QString &ip, const QByteArray &frame);

    // 现有的 / 新增的统一日志
    void log(const QString& line);

    // ====== 新增：名称变化通知（QML 自动刷新） ======
    void namesChanged();

private slots:
    void onNewConnection();
    void onReadyRead();
    void onClientDisconnected();

private:
    void refreshHostIPs();
    static QString peerName(QTcpSocket *s);
    static QString normalizeIp(const QString& maybeV6mapped); // ::ffff:1.2.3.4 → 1.2.3.4
    QString ipOfIndex(int index) const;

    void createServerIfNeeded();
    void destroyServer();

    // 持久化名称
    void loadNames();
    void saveNames() const;

private:
    QTcpServer  *m_server = nullptr;
    QStringList  m_hostIPv4List;
    QString      m_bindAddress = QStringLiteral("0.0.0.0");
    QList<QTcpSocket*> m_clients;
    int m_activeIndex = -1; // -1=群发，其它=clientList 下标
    int m_activeClient = -1;
    bool m_listening = false;

    // ====== 新增：IP→Name 映射 ======
    QHash<QString, QString> m_ipName;
};
