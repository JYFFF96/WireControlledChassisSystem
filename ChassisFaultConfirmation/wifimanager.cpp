#include "wifimanager.h"
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QDateTime>
#include <QSettings>
#include <QDebug>


#if defined (Q_OS_ANDROID)
#include <QtCore/QJniObject>
#endif

#if defined (Q_OS_ANDROID)
static inline QJniObject androidContext() {
    return QJniObject::callStaticObjectMethod(
        "org/qtproject/qt/android/QtNative",
        "context",
        "()Landroid/content/Context;");
}
#endif

static QString ts()
{
    return QDateTime::currentDateTime().toString("yyyy.MM.dd hh:mm:ss.zzz");
}

WifiManager::WifiManager(QObject *parent)
    : QObject(parent), m_server(new QTcpServer(this))
{
    refreshHostIPs();
    loadNames(); // 读取历史命名
    connect(m_server, &QTcpServer::newConnection,
            this, &WifiManager::onNewConnection);
}

void WifiManager::refreshHostIPs() {
    QStringList list;
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        if (!(iface.flags() & QNetworkInterface::IsUp) ||
            !(iface.flags() & QNetworkInterface::IsRunning) ||
            (iface.flags() & QNetworkInterface::IsLoopBack))
            continue;

        for (const QNetworkAddressEntry &e : iface.addressEntries()) {
            const QHostAddress ip = e.ip();
            if (ip.protocol() == QAbstractSocket::IPv4Protocol)
                list << ip.toString();
        }
    }
    list.removeDuplicates();
    list.sort();
    if (list.isEmpty())
        list << QStringLiteral("127.0.0.1");

    if (m_hostIPv4List != list) {
        m_hostIPv4List = list;
        emit hostListChanged();
    }
}

void WifiManager::setBindAddress(const QString &addr) {
    if (m_bindAddress == addr) return;
    m_bindAddress = addr;
    emit bindAddressChanged();
}

bool WifiManager::startListening(quint16 port) {
    // 每次都以“全新 server”启动，避免上次状态残留
    destroyServer();
    createServerIfNeeded();

    QHostAddress addr = QHostAddress::AnyIPv4;
    if (!m_bindAddress.isEmpty() && m_bindAddress != "0.0.0.0") {
        addr = QHostAddress(m_bindAddress);
    }

    const bool ok = m_server->listen(addr, quint16(port));
    if (!ok) {
        emit log(QStringLiteral("[WiFi] 监听失败: %1:%2 (%3)")
                     .arg(addr.toString()).arg(port).arg(m_server->errorString()));
        m_listening = false;
        emit listeningChanged(false);
        return false;
    }

    emit log(QStringLiteral("[WiFi] 监听中: %1:%2").arg(addr.toString()).arg(port));
    m_listening = true;
    emit listeningChanged(true);

#if defined(Q_OS_ANDROID)
    QJniObject ctx = androidContext();
    QJniObject::callStaticMethod<void>(
        "org/qthelper/KeepAliveService",
        "startService",
        "(Landroid/content/Context;)V",
        ctx.object<jobject>());
#endif

    return true;
}

void WifiManager::stopListening() {
    emit log(QStringLiteral("[WiFi] 停止监听"));
    destroyServer();   // 统一做清理：关闭 clients、清空列表、置空指针、发信号
#ifdef Q_OS_ANDROID
    QJniObject ctx = androidContext();
    QJniObject::callStaticMethod<void>(
        "org/qthelper/KeepAliveService",
        "stopService",
        "(Landroid/content/Context;)V",
        ctx.object<jobject>());
#endif
}

void WifiManager::onNewConnection() {
    if (!m_server) return;
    while (auto *sock = m_server->nextPendingConnection()) {
        m_clients << sock;
        connect(sock, &QTcpSocket::readyRead,    this, &WifiManager::onReadyRead);
        connect(sock, &QTcpSocket::disconnected, this, &WifiManager::onClientDisconnected);
        const QString peer = peerName(sock);
        const QString ip   = normalizeIp(sock->peerAddress().toString());
        // 新设备：填默认名（如“设备1/设备2…”或直接用 IP）
        if (!m_ipName.contains(ip)) {
            // 默认名：Device-<last octet>，找不到就用 IP
            QString def = ip;
            const int p = ip.lastIndexOf('.');
            if (p > 0 && p+1 < ip.size())
                def = QString("设备%1").arg(ip.mid(p+1));
            m_ipName.insert(ip, def);
            saveNames();
            emit namesChanged();
        }

        emit log(QString("[%1][WiFi] client connected: %2").arg(ts()).arg(peer));
        emit newClientConnected(peer);
    }
    emit clientsChanged();

    // 第一次有客户端时，如当前为群发模式(-1)，可选地锁定第一个（保留现逻辑）
    if (m_activeIndex == -1 && !m_clients.isEmpty()) {
        m_activeIndex = 0;
        emit activeClientChanged();
        emit log(QString("[%1][WiFi] activeClient -> %2").arg(ts()).arg(m_activeIndex));
    }
}

void WifiManager::onClientDisconnected() {
    auto *sock = qobject_cast<QTcpSocket*>(sender());
    const QString peer = peerName(sock);
    int idx = m_clients.indexOf(sock);
    if (idx >= 0) {
        m_clients.removeAt(idx);
        sock->deleteLater();
        emit log(QString("[%1][WiFi] client disconnected: %2 (idx=%3)")
                     .arg(ts()).arg(peer).arg(idx));
        emit clientsChanged();
        emit namesChanged(); // nameList 也依赖在线顺序，刷新一下

        // 调整 activeIndex
        if (m_clients.isEmpty()) {
            if (m_activeIndex != -1) { m_activeIndex = -1; emit activeClientChanged(); }
        } else if (m_activeIndex == idx) {
            m_activeIndex = qMin(m_activeIndex, m_clients.size()-1);
            emit activeClientChanged();
        } else if (m_activeIndex > idx) {
            m_activeIndex -= 1;
            emit activeClientChanged();
        }
    }
}

void WifiManager::onReadyRead() {
    if (QTcpSocket *sock = qobject_cast<QTcpSocket*>(sender())) {
        const QByteArray data = sock->readAll();
        emit log(QString("[%1][WiFi] recv %2 bytes from %3: \"%4\"")
                     .arg(ts()).arg(data.size()).arg(peerName(sock),
                          QString::fromUtf8(data)));
        const QString ip = normalizeIp(sock->peerAddress().toString());
        emit dataReceived(data);
        emit frameDecoded(data); // 如需解帧，可在此解析后再发
        emit frameDecodedWithIp(ip, data);
    }
}

qint64 WifiManager::sendToAll(const QByteArray &data) {
    qint64 total = 0;
    for (QTcpSocket *s : m_clients) {
        if (!s || s->state() != QAbstractSocket::ConnectedState) continue;
        qint64 n = s->write(data);
        s->flush();   // 立即冲刷
        if (n > 0) total += n;
        emit log(QString("[%1][WiFi] send %2 bytes -> %3: \"%4\"")
                     .arg(ts()).arg(n).arg(peerName(s), QString::fromUtf8(data)));
    }
    return total;
}

qint64 WifiManager::sendTo(int index, const QByteArray &data) {
    if (index < 0) return sendToAll(data); // -1 群发
    if (index >= 0 && index < m_clients.size()) {
        QTcpSocket *s = m_clients.at(index);
        if (s && s->state() == QAbstractSocket::ConnectedState) {
            qint64 n = s->write(data);
            s->flush();  // 立即冲刷
            emit log(QString("[%1][WiFi] send %2 bytes -> [%3]%4: \"%5\"")
                         .arg(ts()).arg(n).arg(index).arg(peerName(s),
                              QString::fromUtf8(data)));
            return n;
        }
    }
    emit log(QString("[%1][WiFi] send failed: invalid index=%2 or no client")
                 .arg(ts()).arg(index));
    return 0;
}

// 根据 activeClient 自动路由
qint64 WifiManager::sendText(const QString &s) {
    const QByteArray data = s.toUtf8();
    if (m_activeIndex >= 0)
        return sendTo(m_activeIndex, data);
    return sendToAll(data);
}

int WifiManager::indexForIp(const QString &ip) const
{
    const QString key = normalizeIp(ip);
    for (int i = 0; i < m_clients.size(); ++i) {
        const QTcpSocket* s = m_clients.at(i);
        if (!s) continue;
        if (normalizeIp(s->peerAddress().toString()) == key)
            return i;
    }
    return -1;
}

QStringList WifiManager::clientList() const {
    QStringList list;
    list.reserve(m_clients.size());
    for (QTcpSocket *s : m_clients) list << peerName(s);
    return list;
}

// ==== 名称相关 ====
QStringList WifiManager::nameList() const {
    QStringList list;
    list.reserve(m_clients.size());
    for (QTcpSocket *s : m_clients) {
        const QString ip = normalizeIp(s->peerAddress().toString());
        const QString name = m_ipName.value(ip, ip);
        list << name;
    }
    return list;
}

QString WifiManager::nameForIp(const QString &ip) const {
    const QString key = normalizeIp(ip);
    return m_ipName.value(key, key);
}

void WifiManager::setNameForIp(const QString &ip, const QString &name) {
    const QString key = normalizeIp(ip);
    if (name.isEmpty()) return;
    if (m_ipName.value(key) == name) return;
    m_ipName.insert(key, name);
    saveNames();
    emit namesChanged();
}

bool WifiManager::renameClient(int index, const QString &name) {
    if (index < 0 || index >= m_clients.size()) return false;
    if (name.isEmpty()) return false;
    const QString ip = normalizeIp(m_clients.at(index)->peerAddress().toString());
    if (m_ipName.value(ip) == name) return true;
    m_ipName.insert(ip, name);
    saveNames();
    emit namesChanged();
    return true;
}

void WifiManager::setActiveClient(int idx) {
    int newIdx = idx;
    if (m_clients.isEmpty()) newIdx = -1;
    else if (idx >= m_clients.size()) newIdx = m_clients.size()-1;
    if (m_activeIndex == newIdx) return;
    m_activeIndex = newIdx;
    emit activeClientChanged();
    emit log(QString("[%1][WiFi] activeClient set -> %2").arg(ts()).arg(m_activeIndex));
}

QString WifiManager::peerName(QTcpSocket *s) {
    if (!s) return QString();
    return QStringLiteral("%1:%2")
        .arg(s->peerAddress().toString())
        .arg(s->peerPort());
}

QString WifiManager::normalizeIp(const QString &maybeV6mapped) {
    if (maybeV6mapped.startsWith("::ffff:"))
        return maybeV6mapped.mid(7);
    return maybeV6mapped;
}

QString WifiManager::ipOfIndex(int index) const {
    if (index < 0 || index >= m_clients.size()) return QString();
    return normalizeIp(m_clients.at(index)->peerAddress().toString());
}

void WifiManager::createServerIfNeeded() {
    if (m_server) return;
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection,
            this, &WifiManager::onNewConnection);
    connect(m_server, &QTcpServer::acceptError, this, [this](QAbstractSocket::SocketError e){
        emit log(QStringLiteral("[WiFi] acceptError = %1").arg(int(e)));
    });
}

void WifiManager::destroyServer() {
    if (!m_server) return;

    // 先关所有客户端
    for (QTcpSocket* s : std::as_const(m_clients)) {
        if (!s) continue;
        s->disconnect(this);
        s->abort();   // 立即断开
        s->close();
        s->deleteLater();
    }
    m_clients.clear();
    emit clientsChanged();
    emit namesChanged();

    m_activeClient = -1;
    emit activeClientChanged();

    // 再关 server 本体
    if (m_server->isListening()) m_server->close();
    m_server->disconnect(this);
    m_server->deleteLater();
    m_server = nullptr;

    if (m_listening) {
        m_listening = false;
        emit listeningChanged(false);
    }
}

// ====== 持久化名称（QSettings） ======
void WifiManager::loadNames() {
    QSettings st;
    st.beginGroup("WifiNames");
    const QStringList keys = st.childKeys();
    for (const QString& k : keys) {
        const QString v = st.value(k).toString();
        if (!k.isEmpty() && !v.isEmpty())
            m_ipName.insert(k, v);
    }
    st.endGroup();
}

void WifiManager::saveNames() const {
    QSettings st;
    st.beginGroup("WifiNames");
    st.remove(""); // 清空组
    for (auto it = m_ipName.constBegin(); it != m_ipName.constEnd(); ++it)
        st.setValue(it.key(), it.value());
    st.endGroup();
}
