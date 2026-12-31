#pragma once

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>

class SerialManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList portNames READ portNames NOTIFY portNamesChanged)
    // 连接状态（对 QML 兼容：connected / opened / isOpened 都提供）
    Q_PROPERTY(bool connected READ isOpened NOTIFY connectedChanged)
    Q_PROPERTY(bool opened READ isOpened NOTIFY connectedChanged)
    Q_PROPERTY(bool isOpened READ isOpened NOTIFY connectedChanged)
    Q_PROPERTY(QString currentPort READ currentPort NOTIFY connectedChanged)
    Q_PROPERTY(int baudRate READ baudRate NOTIFY connectedChanged)

public:
    explicit SerialManager(QObject *parent=nullptr);

    QStringList portNames() const { return m_ports; }
    bool isOpened() const { return m_port.isOpen(); }
    QString currentPort() const { return m_port.portName(); }
    int baudRate() const { return m_port.baudRate(); }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool open(const QString &name, int baud);
    Q_INVOKABLE void close();
    Q_INVOKABLE qint64 send(const QByteArray &data);
    Q_INVOKABLE qint64 sendText(const QString &s) { return send(s.toUtf8()); }

signals:
    void portNamesChanged();
    void connectedChanged();
    void dataReceived(const QByteArray &data);
    void frameDecoded(const QByteArray &frame);

private slots:
    void pollPorts();
    void onReadyRead();

private:
    void setPorts(const QStringList &list);

    QSerialPort m_port;
    QStringList m_ports;
    QTimer      m_poll;
};
