#include "canthread.h"
#include "ControlCAN.h"
#include <QTime>
#include <QCoreApplication>
#include <QMetaType>
#include <string.h>
#include "common.h"

CANThread::CANThread()
{
    stopped = false;
    //qRegisterMetaType<VCI_CAN_OBJ>("VCI_CAN_OBJ");
    //qRegisterMetaType<unsigned int>("DWORD");
}

void CANThread::stop()
{
    stopped = true;
}


//1.打开设备
bool CANThread::openDevice(UINT deviceType,UINT debicIndex,UINT baundRate,int canIndex, int mode)
{
    m_deviceType = deviceType;/* USBCAN-2A或USBCAN-2C或CANalyst-II */
    m_debicIndex = debicIndex;/* 第1个设备 */
    m_baundRate = baundRate;
    canind = canIndex;
    this->mode = mode;
    unsigned int dwRel;
    dwRel = VCI_OpenDevice(m_deviceType, m_debicIndex, canind);
    if(dwRel != 1)
        return false;

    if (!initCAN()) {
        return false;
    }
    if (!startCAN()) {
        return false;
    }
    return true;
}

//2.初始化CAN
bool CANThread::initCAN()
{
    unsigned int dwRel = VCI_ClearBuffer(m_deviceType, m_debicIndex, canind);
    VCI_INIT_CONFIG vic;
    vic.AccCode=0x80000008;
    vic.AccMask=0xFFFFFFFF;
    vic.Filter=1;
    vic.Mode=mode;
    switch (m_baundRate) {
    case 10:
        vic.Timing0=0x31;
        vic.Timing1=0x1c;
        break;
    case 20:
        vic.Timing0=0x18;
        vic.Timing1=0x1c;
        break;
    case 40:
        vic.Timing0=0x87;
        vic.Timing1=0xff;
        break;
    case 50:
        vic.Timing0=0x09;
        vic.Timing1=0x1c;
        break;
    case 80:
        vic.Timing0=0x83;
        vic.Timing1=0xff;
        break;
    case 100:
        vic.Timing0=0x04;
        vic.Timing1=0x1c;
        break;
    case 125:
        vic.Timing0=0x03;
        vic.Timing1=0x1c;
        break;
    case 200:
        vic.Timing0=0x81;
        vic.Timing1=0xfa;
        break;
    case 250:
        vic.Timing0=0x01;
        vic.Timing1=0x1c;
        break;
    case 400:
        vic.Timing0=0x80;
        vic.Timing1=0xfa;
        break;
    case 500:
        vic.Timing0=0x00;
        vic.Timing1=0x1c;
        break;
    case 666:
        vic.Timing0=0x80;
        vic.Timing1=0xb6;
        break;
    case 800:
        vic.Timing0=0x00;
        vic.Timing1=0x16;
        break;
    case 1000:
        vic.Timing0=0x00;
        vic.Timing1=0x14;
        break;
    case 33:
        vic.Timing0=0x09;
        vic.Timing1=0x6f;
        break;
    case 66:
        vic.Timing0=0x04;
        vic.Timing1=0x6f;
        break;
    case 83:
        vic.Timing0=0x03;
        vic.Timing1=0x6f;
        break;
    default:
        break;
    }
    dwRel = VCI_InitCAN(m_deviceType, m_debicIndex, canind, &vic);
    if(dwRel !=1)
        return false;
    else
        qDebug()<<"init success";

    VCI_BOARD_INFO vbi;
    dwRel = VCI_ReadBoardInfo(m_deviceType, m_debicIndex, &vbi);
    if(dwRel != 1)
        return false;
    else
        emit boardInfo(vbi);
    return true;
}

//3.启动CAN
bool CANThread::startCAN()
{
    if(VCI_StartCAN(m_deviceType, m_debicIndex, canind) !=1)
    {
        qDebug()<<"start 0 fail.";
        return false;
    }
    else
        qDebug()<<"start 0 success.";

    return true;
}

//4.发送数据
bool CANThread::sendData(UINT channel,UINT ID,BYTE remoteFlag,BYTE externFlag,const unsigned char *data,BYTE len)
{
    unsigned int dwRel;
    VCI_CAN_OBJ vco;
    vco.ID = ID ;
    vco.RemoteFlag = remoteFlag;
    vco.ExternFlag = externFlag;
    vco.DataLen = len;
    for(UINT j = 0;j < len;j++)
        vco.Data[j] = data[j];
    dwRel = VCI_Transmit(m_deviceType, m_debicIndex, canind,&vco,1);
    emit sendSignal(dwRel, vco);
    if(dwRel>0)
        return true;
    else
        return false;

}

void CANThread::TransmitCANThread(VCI_CAN_OBJ data)
{
    unsigned int dwRel;
    dwRel = VCI_Transmit(m_deviceType, m_debicIndex, canind,&data,1);
    emit sendSignal(dwRel, data);
}

//5.关闭设备
void CANThread::closeDevice()
{
    VCI_CloseDevice(m_deviceType, m_debicIndex);
}

//0.复位设备，  复位后回到3
bool CANThread::reSetCAN()
{
    if(VCI_ResetCAN(m_deviceType, m_debicIndex, 0) !=1)
    {
        qDebug()<<"reset 0 fail.";
        return false;
    }
    else
        qDebug()<<"reset 0 success.";
    if(VCI_ResetCAN(m_deviceType, m_debicIndex, 1) !=1)
    {
        qDebug()<<"reset 1 fail.";
        return false;
    }
    else
        qDebug()<<"reset 1 success.";
    return true;
}

void CANThread::SendHeartFrame(QByteArray data)
{
    sendData(0, 0x10A, 0, 0,
             reinterpret_cast<const unsigned char*>(data.constData()), 8);
}



void CANThread::run()
{
    while (!stopped)
    {
        VCI_CAN_OBJ vco[2500];
        const unsigned int count = VCI_Receive(m_deviceType, m_debicIndex, canind, vco, 2500, 0);

        if (count > 0)
        {
            for (unsigned int i = 0; i < count; ++i)
            {
                const VCI_CAN_OBJ &frame = vco[i];

                switch (frame.ID)
                {
                case 0x20B:
                {
                    VehStat stat = parseVehStat(frame);
                    emit vehStatUpdated(stat);

                    CanFrameItem item = makeVehStatFrameItem(frame, stat);
                    emit frameItemReady(item);
                    break;
                }
                case 0x21B:
                {
                    StrStat stat = parseStrStat(frame);

                    emit strStatUpdated(stat);

                    CanFrameItem item = makeStrStatFrameItem(frame, stat);
                    emit frameItemReady(item);
                    break;
                }
                case 0x22B:
                {
                    AccStat stat = parseAccStat(frame);
                    emit accStatUpdated(stat);

                    CanFrameItem item = makeAccStatFrameItem(frame, stat);
                    emit frameItemReady(item);
                    break;
                }
                case 0x23B:
                {
                    BrkStat stat = parseBrkStat(frame);
                    emit brkStatUpdated(stat);

                    CanFrameItem item = makeBrkStatFrameItem(frame, stat);
                    emit frameItemReady(item);
                    break;
                }
                case 0x24B:
                {
                    LightStat stat = parseLightStat(frame);
                    emit lightStatUpdated(stat);

                    CanFrameItem item = makeLightStatFrameItem(frame, stat);
                    emit frameItemReady(item);
                    break;
                }
                default:
                    break;
                }
            }
        }

        QThread::msleep(10);
    }

    stopped = false;
}

void CANThread::sleep(int msec)
{
   QTime dieTime = QTime::currentTime().addMSecs(msec);
   while( QTime::currentTime() < dieTime )
       QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
}
