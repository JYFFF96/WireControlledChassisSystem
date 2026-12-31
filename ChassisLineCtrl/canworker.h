#pragma once

#include <QObject>
#include <QTimer>
#include <QMutex>
#include "ControlCAN.h"
#include "common.h"

class CANWorker : public QObject
{
    Q_OBJECT
public:
    explicit CANWorker(QObject *parent = nullptr);
    ~CANWorker();

public slots:
    void openDevice(int deviceType, int deviceIndex, int baudRate, int canIndex, int mode);
    void closeDevice();

    void startReceive();
    void stopReceive();

    void startHeart();
    void stopHeart();

    void updateVehCtrlCmd(const VehCtrlCmd &cmd);

    void sendVehCtrlOnce(const VehCtrlCmd &cmd);
    void sendStrCtrlOnce(const StrCtrlCmd &cmd);
    void sendAccCtrlOnce(const AccCtrlCmd &cmd);
    void sendBrkCtrlOnce(const BrkCtrlCmd &cmd);
    void sendLightCtrlOnce(const LightCtrlCmd &cmd);
    void sendCanFrame(const VCI_CAN_OBJ &data);

private slots:
    void onHeartTimeout();
    void onPollTimeout();

signals:
    void deviceOpened(bool ok, const QString &msg);
    void deviceClosed();

    void boardInfo(VCI_BOARD_INFO vbi);
    void sendSignal(bool ok, VCI_CAN_OBJ data);

    void vehStatUpdated(VehStat stat);
    void strStatUpdated(StrStat stat);
    void accStatUpdated(AccStat stat);
    void brkStatUpdated(BrkStat stat);
    void lightStatUpdated(LightStat stat);

    void frameItemReady(CanFrameItem item);

private:
    bool initCAN();
    bool startCAN();
    bool sendData(UINT channel, UINT ID, BYTE remoteFlag, BYTE externFlag,
                  const unsigned char *data, BYTE len);

private:
    UINT m_deviceType = 0;
    UINT m_deviceIndex = 0;
    UINT m_baudRate = 0;
    int  m_canIndex = 0;
    int  m_mode = 0;

    bool m_opened = false;
    bool m_receiving = false;

    // 0x24B LightStatCnt：协议启用，4-bit 范围 0~15。
    bool m_hasLastLightStatCnt = false;
    quint8 m_lastLightStatCnt = 0;

    QTimer *m_heartTimer = nullptr;
    QTimer *m_pollTimer = nullptr;

    QMutex m_cmdMutex;
    VehCtrlCmd m_vehCtrlCmd;
};
