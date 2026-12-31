#include "canworker.h"
#include <QDebug>
#include <cstring>

CANWorker::CANWorker(QObject *parent)
    : QObject(parent)
{
    m_heartTimer = new QTimer(this);
    m_heartTimer->setInterval(30);
    m_heartTimer->setTimerType(Qt::PreciseTimer);
    connect(m_heartTimer, &QTimer::timeout, this, &CANWorker::onHeartTimeout);

    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(5);
    connect(m_pollTimer, &QTimer::timeout, this, &CANWorker::onPollTimeout);

    std::memset(&m_vehCtrlCmd, 0, sizeof(m_vehCtrlCmd));
}

CANWorker::~CANWorker()
{
    closeDevice();
}

void CANWorker::openDevice(int deviceType, int deviceIndex, int baudRate, int canIndex, int mode)
{
    if (m_opened)
    {
        emit deviceOpened(true, QStringLiteral("设备已打开"));
        return;
    }

    m_deviceType  = static_cast<UINT>(deviceType);
    m_deviceIndex = static_cast<UINT>(deviceIndex);
    m_baudRate    = static_cast<UINT>(baudRate);
    m_canIndex    = canIndex;
    m_mode        = mode;

    const unsigned int rel = VCI_OpenDevice(m_deviceType, m_deviceIndex, m_canIndex);
    if (rel != 1)
    {
        emit deviceOpened(false, QStringLiteral("VCI_OpenDevice 失败"));
        return;
    }

    if (!initCAN())
    {
        VCI_CloseDevice(m_deviceType, m_deviceIndex);
        emit deviceOpened(false, QStringLiteral("VCI_InitCAN 失败"));
        return;
    }

    if (!startCAN())
    {
        VCI_CloseDevice(m_deviceType, m_deviceIndex);
        emit deviceOpened(false, QStringLiteral("VCI_StartCAN 失败"));
        return;
    }

    m_opened = true;
    emit deviceOpened(true, QStringLiteral("设备打开成功"));
}

void CANWorker::closeDevice()
{
    stopHeart();
    stopReceive();

    if (m_opened)
    {
        VCI_CloseDevice(m_deviceType, m_deviceIndex);
        m_opened = false;
        emit deviceClosed();
    }
}

void CANWorker::startReceive()
{
    if (!m_opened)
        return;

    if (m_receiving)
        return;

    // 每次重新开始接收时重新建立 0x24B 计数器基准。
    m_hasLastLightStatCnt = false;
    m_lastLightStatCnt = 0;

    m_receiving = true;
    m_pollTimer->start();
}

void CANWorker::stopReceive()
{
    m_receiving = false;
    if (m_pollTimer->isActive())
        m_pollTimer->stop();
}

void CANWorker::startHeart()
{
    if (!m_opened)
        return;

    {
        QMutexLocker locker(&m_cmdMutex);
        m_vehCtrlCmd.cnt = 0;
    }

    if (!m_heartTimer->isActive())
        m_heartTimer->start();
}

void CANWorker::stopHeart()
{
    if (m_heartTimer->isActive())
        m_heartTimer->stop();
}

void CANWorker::updateVehCtrlCmd(const VehCtrlCmd &cmd)
{
    QMutexLocker locker(&m_cmdMutex);
    m_vehCtrlCmd = cmd;
}

void CANWorker::sendVehCtrlOnce(const VehCtrlCmd &cmd)
{
    if (!m_opened)
        return;

    QByteArray data = packVehCtrlCmd(const_cast<VehCtrlCmd &>(cmd));
    sendData(0, 0x10A, 0, 0,
             reinterpret_cast<const unsigned char*>(data.constData()), 8);
}

void CANWorker::sendStrCtrlOnce(const StrCtrlCmd &cmd)
{
    if (!m_opened)
        return;

    QByteArray data = packStrCtrlCmd(const_cast<StrCtrlCmd &>(cmd));
    sendData(0, 0x11A, 0, 0,
             reinterpret_cast<const unsigned char*>(data.constData()), 8);
}

void CANWorker::sendAccCtrlOnce(const AccCtrlCmd &cmd)
{
    if (!m_opened)
        return;

    QByteArray data = packAccCtrlCmd(const_cast<AccCtrlCmd &>(cmd));
    sendData(0, 0x12A, 0, 0,
             reinterpret_cast<const unsigned char*>(data.constData()), 8);
}

void CANWorker::sendBrkCtrlOnce(const BrkCtrlCmd &cmd)
{
    if (!m_opened)
        return;

    QByteArray data = packBrkCtrlCmd(const_cast<BrkCtrlCmd &>(cmd));
    sendData(0, 0x13A, 0, 0,
             reinterpret_cast<const unsigned char*>(data.constData()), 8);
}

void CANWorker::sendLightCtrlOnce(const LightCtrlCmd &cmd)
{
    if (!m_opened)
        return;

    QByteArray data = packLightCtrlCmd(const_cast<LightCtrlCmd &>(cmd));
    sendData(0, 0x14A, 0, 0,
             reinterpret_cast<const unsigned char*>(data.constData()), 8);
}

void CANWorker::sendCanFrame(const VCI_CAN_OBJ &data)
{
    if (!m_opened)
        return;

    VCI_CAN_OBJ frame = data;
    const unsigned int rel = VCI_Transmit(m_deviceType, m_deviceIndex, m_canIndex, &frame, 1);
    emit sendSignal(rel > 0, frame);
}

void CANWorker::onHeartTimeout()
{
    if (!m_opened)
        return;

    VehCtrlCmd cmd;
    {
        QMutexLocker locker(&m_cmdMutex);
        cmd = m_vehCtrlCmd;
    }

    QByteArray data = packVehCtrlCmd(cmd);
    sendData(0, 0x10A, 0, 0,
             reinterpret_cast<const unsigned char*>(data.constData()), 8);

    {
        QMutexLocker locker(&m_cmdMutex);
        ++m_vehCtrlCmd.cnt;
    }
}

void CANWorker::onPollTimeout()
{
    if (!m_opened || !m_receiving)
        return;

    VCI_CAN_OBJ vco[2500];
    const unsigned int count = VCI_Receive(m_deviceType, m_deviceIndex, m_canIndex, vco, 2500, 0);

    if (count == 0)
        return;

    for (unsigned int i = 0; i < count; ++i)
    {
        const VCI_CAN_OBJ &frame = vco[i];

        switch (frame.ID)
        {
        case 0x20B:
        {
            VehStat stat = parseVehStat(frame);
            emit vehStatUpdated(stat);
            emit frameItemReady(makeVehStatFrameItem(frame, stat));
            break;
        }
        case 0x21B:
        {
            StrStat stat = parseStrStat(frame);
            emit strStatUpdated(stat);
            emit frameItemReady(makeStrStatFrameItem(frame, stat));
            break;
        }
        case 0x22B:
        {
            AccStat stat = parseAccStat(frame);
            emit accStatUpdated(stat);
            emit frameItemReady(makeAccStatFrameItem(frame, stat));
            break;
        }
        case 0x23B:
        {
            BrkStat stat = parseBrkStat(frame);
            emit brkStatUpdated(stat);
            emit frameItemReady(makeBrkStatFrameItem(frame, stat));
            break;
        }
        case 0x24B:
        {
            // LightStat 报文长度为 8 Byte；长度不足时不解析，避免把默认值当成有效状态。
            if (frame.DataLen < 8)
            {
                qWarning() << QStringLiteral("[CAN] 0x24B 灯光状态报文长度错误，实际长度:")
                           << frame.DataLen;
                break;
            }

            // 协议：LightStatCnt 位于 Byte6，启用，取值范围 0~15；按 4-bit 循环递增。
            // LightStatCks 位于 Byte7，但协议标记为“未启用”，因此不做校验。
            const quint8 currentCnt = frame.Data[6];
            if (currentCnt > 0x0F)
            {
                qWarning() << QStringLiteral("[CAN] 0x24B 灯光状态 CNT 超出协议范围 0~15，实际值:")
                           << currentCnt;
            }
            else
            {
                if (m_hasLastLightStatCnt)
                {
                    const quint8 expectedCnt = static_cast<quint8>((m_lastLightStatCnt + 1) & 0x0F);
                    if (currentCnt != expectedCnt)
                    {
                        qWarning() << QStringLiteral("[CAN] 0x24B 灯光状态 CNT 不连续，期望:")
                                   << expectedCnt << QStringLiteral("实际:") << currentCnt;
                    }
                }

                m_lastLightStatCnt = currentCnt;
                m_hasLastLightStatCnt = true;
            }

            LightStat stat = parseLightStat(frame);
            emit lightStatUpdated(stat);
            emit frameItemReady(makeLightStatFrameItem(frame, stat));
            break;
        }
        default:
            break;
        }
    }
}

bool CANWorker::initCAN()
{
    unsigned int dwRel = VCI_ClearBuffer(m_deviceType, m_deviceIndex, m_canIndex);
    Q_UNUSED(dwRel);

    VCI_INIT_CONFIG vic;
    vic.AccCode = 0x80000008;
    vic.AccMask = 0xFFFFFFFF;
    vic.Filter  = 1;
    vic.Mode    = static_cast<BYTE>(m_mode);

    switch (m_baudRate)
    {
    case 10:   vic.Timing0=0x31; vic.Timing1=0x1c; break;
    case 20:   vic.Timing0=0x18; vic.Timing1=0x1c; break;
    case 40:   vic.Timing0=0x87; vic.Timing1=0xff; break;
    case 50:   vic.Timing0=0x09; vic.Timing1=0x1c; break;
    case 80:   vic.Timing0=0x83; vic.Timing1=0xff; break;
    case 100:  vic.Timing0=0x04; vic.Timing1=0x1c; break;
    case 125:  vic.Timing0=0x03; vic.Timing1=0x1c; break;
    case 200:  vic.Timing0=0x81; vic.Timing1=0xfa; break;
    case 250:  vic.Timing0=0x01; vic.Timing1=0x1c; break;
    case 400:  vic.Timing0=0x80; vic.Timing1=0xfa; break;
    case 500:  vic.Timing0=0x00; vic.Timing1=0x1c; break;
    case 666:  vic.Timing0=0x80; vic.Timing1=0xb6; break;
    case 800:  vic.Timing0=0x00; vic.Timing1=0x16; break;
    case 1000: vic.Timing0=0x00; vic.Timing1=0x14; break;
    case 33:   vic.Timing0=0x09; vic.Timing1=0x6f; break;
    case 66:   vic.Timing0=0x04; vic.Timing1=0x6f; break;
    case 83:   vic.Timing0=0x03; vic.Timing1=0x6f; break;
    default:   break;
    }

    dwRel = VCI_InitCAN(m_deviceType, m_deviceIndex, m_canIndex, &vic);
    if (dwRel != 1)
        return false;

    VCI_BOARD_INFO vbi;
    dwRel = VCI_ReadBoardInfo(m_deviceType, m_deviceIndex, &vbi);
    if (dwRel == 1)
        emit boardInfo(vbi);

    return true;
}

bool CANWorker::startCAN()
{
    return VCI_StartCAN(m_deviceType, m_deviceIndex, m_canIndex) == 1;
}

bool CANWorker::sendData(UINT channel, UINT ID, BYTE remoteFlag, BYTE externFlag,
                         const unsigned char *data, BYTE len)
{
    Q_UNUSED(channel);

    VCI_CAN_OBJ vco;
    std::memset(&vco, 0, sizeof(vco));

    vco.ID = ID;
    vco.RemoteFlag = remoteFlag;
    vco.ExternFlag = externFlag;
    vco.DataLen = len;

    for (UINT i = 0; i < len; ++i)
        vco.Data[i] = data[i];

    const unsigned int rel = VCI_Transmit(m_deviceType, m_deviceIndex, m_canIndex, &vco, 1);
    emit sendSignal(rel > 0, vco);
    return rel > 0;
}
