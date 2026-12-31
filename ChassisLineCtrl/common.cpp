#include "common.h"
#include <QDebug>

VehStat parseVehStat(const VCI_CAN_OBJ &frame)
{
    VehStat s{};
    if (frame.DataLen < 8)
        return s;

    const quint8 *d = frame.Data;

    s.vehModeStat = (d[0] >> 0) & 0x03;
    s.gearStat    = (d[0] >> 2) & 0x03;
    s.vehFault    = d[1];

    // Motorola 16bit 更可能是跨前一个字节
    s.battUdc = (static_cast<quint16>(d[2]) << 8) | d[3];
    s.battSOC = (static_cast<quint16>(d[4]) << 8) | d[5];

    s.cnt = d[6];
    s.cks = d[7];

    return s;
}
static quint16 be16(const quint8 *d, int index)
{
    return (static_cast<quint16>(d[index]) << 8) |
           static_cast<quint16>(d[index + 1]);
}
StrStat parseStrStat(const VCI_CAN_OBJ &frame)
{

    StrStat s{};


    const quint8 *d = reinterpret_cast<const quint8 *>(frame.Data);

    // 1) 方向盘角度                 // 例如 FF 38 -> 65336
    s.strAngAct    = be16(d, 0); // -> -200

    // 2) 方向盘转速（按你当前测试逻辑）
    s.strAngRateAct = (static_cast<quint16>(d[2]) << 4) |
                      static_cast<quint16>((d[3] >> 4) & 0x0F);

    // 3) 模式
    s.strModeStat = d[4] & 0x03;

    // 4) 故障
    s.strFault = (d[4] >> 2) & 0x0F;

    // 5) 计数器 / 校验
    s.cnt = d[6];
    s.cks = d[7];




    return s;
}

AccStat parseAccStat(const VCI_CAN_OBJ &frame)
{
    AccStat s{};
    if (frame.DataLen < 8)
        return s;

    const quint8 *d = reinterpret_cast<const quint8 *>(frame.Data);

    // 这两个位域我先沿用你当前写法
    s.accModeStat = (d[0] >> 0) & 0x03;
    s.accFault    = (d[0] >> 2) & 0x03;

    // VehSpdAct: StartBit=24, Len=16 -> d[2], d[3]
    s.vehSpdAct = (static_cast<quint16>(d[2]) << 8) |
                  static_cast<quint16>(d[3]);

    // MotoSpdAct: StartBit=40, Len=16 -> d[4], d[5]
    s.motoSpdAct = (static_cast<quint16>(d[4]) << 8) |
                   static_cast<quint16>(d[5]);

    // 计数器 / 校验
    s.cnt = d[6];
    s.cks = d[7];

    return s;
}

BrkStat parseBrkStat(const VCI_CAN_OBJ &frame)
{
    BrkStat s{};
    if (frame.DataLen < 8)
        return s;

    const quint8 *d = frame.Data;

    s.brkModeStat  = (d[0] >> 0) & 0x03;

    // 这里先按当前表格习惯做近似映射，后续建议拿实车报文确认
    s.brkPreMaxFB  = d[1];
    s.brkPreAct    = d[2];

    s.brkFault     = d[3] & 0x0F;
    s.brkLightStat = d[4] & 0x01;

    s.cnt = d[6];
    s.cks = d[7];

    return s;
}

LightStat parseLightStat(const VCI_CAN_OBJ &frame)
{
    LightStat s{};
    if (frame.DataLen < 8)
        return s;

    const quint8 *d = frame.Data;

    s.turnLightStat = (d[0] >> 0) & 0x03;   // bit0~1
    s.beamLightStat = (d[0] >> 2) & 0x03;   // bit2~3
    s.hornStat      = (d[0] >> 5) & 0x01;   // bit5

    s.cnt = d[6];
    s.cks = d[7];

    return s;
}

QString frameIdToString(UINT id)
{
    return QString("0x%1").arg(id, 3, 16, QChar('0')).toUpper();
}

QString frameTypeToString(const VCI_CAN_OBJ &frame)
{
    return frame.RemoteFlag ? QStringLiteral("远程帧")
                            : QStringLiteral("数据帧");
}

QString frameFormatToString(const VCI_CAN_OBJ &frame)
{
    return frame.ExternFlag ? QStringLiteral("扩展帧")
                            : QStringLiteral("标准帧");
}

QString rawDataToString(const VCI_CAN_OBJ &frame)
{
    QStringList list;
    for (int i = 0; i < frame.DataLen; ++i)
    {
        list << QString("%1").arg(frame.Data[i], 2, 16, QChar('0')).toUpper();
    }
    return list.join(' ');
}

QString gearToString(quint8 gear)
{
    switch (gear)
    {
    case 0: return QStringLiteral("N");
    case 1: return QStringLiteral("D");
    case 2: return QStringLiteral("R");
    case 3: return QStringLiteral("P");
    default: return QStringLiteral("Unknown");
    }
}

QString vehModeToString(quint8 mode)
{
    switch (mode)
    {
    case 1: return QStringLiteral("遥控驾驶");
    case 3: return QStringLiteral("自动驾驶");
    default: return QStringLiteral("未知");
    }
}

QString vehFaultToString(quint8 fault)
{
    switch (fault)
    {
    case 0:  return QStringLiteral("无故障");
    case 1:  return QStringLiteral("CAN通讯故障");
    case 2:  return QStringLiteral("EPS转向故障");
    case 3:  return QStringLiteral("MCU驱动故障");
    case 4:  return QStringLiteral("EHB制动故障");
    case 5:  return QStringLiteral("急停状态");
    case 6:  return QStringLiteral("BMS电池故障");
    case 7:  return QStringLiteral("EPS通讯故障");
    case 8:  return QStringLiteral("EHB通讯故障");
    case 9:  return QStringLiteral("遥控器数值故障");
    case 10: return QStringLiteral("遥控器CAN通讯故障");
    case 11: return QStringLiteral("遥控器未打开");
    default: return QStringLiteral("未知");
    }
}

QString strModeToString(quint8 mode)
{
    switch (mode)
    {
    case 0: return QStringLiteral("手动驾驶");
    case 1: return QStringLiteral("自动驾驶");
    default: return QStringLiteral("未知");
    }
}

QString strFaultToString(quint8 fault)
{
    switch (fault)
    {
    case 0: return QStringLiteral("无故障");
    case 1: return QStringLiteral("故障");
    default: return QStringLiteral("未知");
    }
}

QString accModeToString(quint8 mode)
{
    switch (mode)
    {
    case 0: return QStringLiteral("手动驾驶");
    case 1: return QStringLiteral("自动驾驶");
    default: return QStringLiteral("未知");
    }
}

QString accFaultToString(quint8 fault)
{
    switch (fault)
    {
    case 0: return QStringLiteral("无故障");
    case 1: return QStringLiteral("故障");
    default: return QStringLiteral("未知");
    }
}

QString brkModeToString(quint8 mode)
{
    switch (mode)
    {
    case 0: return QStringLiteral("手动驾驶");
    case 1: return QStringLiteral("自动驾驶");
    default: return QStringLiteral("未知");
    }
}

QString brkFaultToString(quint8 fault)
{
    switch (fault)
    {
    case 0: return QStringLiteral("无故障");
    case 1: return QStringLiteral("故障");
    default: return QStringLiteral("未知");
    }
}

QString brkLightToString(quint8 state)
{
    switch (state)
    {
    case 0: return QStringLiteral("关闭");
    case 1: return QStringLiteral("打开");
    default: return QStringLiteral("未知");
    }
}

QString turnLightToString(quint8 state)
{
    switch (state)
    {
    case 0: return QStringLiteral("全关");
    case 1: return QStringLiteral("左转向");
    case 2: return QStringLiteral("右转向");
    case 3: return QStringLiteral("双闪");
    default: return QStringLiteral("未知");
    }
}

QString beamLightToString(quint8 state)
{
    switch (state)
    {
    case 0: return QStringLiteral("全关");
    case 1: return QStringLiteral("近光灯");
    case 2: return QStringLiteral("远光灯");
    default: return QStringLiteral("未知");
    }
}

QString hornStatToString(quint8 state)
{
    switch (state)
    {
    case 0: return QStringLiteral("关闭");
    case 1: return QStringLiteral("打开");
    default: return QStringLiteral("未知");
    }
}

CanFrameItem makeVehStatFrameItem(const VCI_CAN_OBJ &frame, const VehStat &stat)
{
    CanFrameItem item;
    item.direction = QStringLiteral("接收");
    item.frameId = frameIdToString(frame.ID);
    item.frameType = frameTypeToString(frame);
    item.frameFormat = frameFormatToString(frame);
    item.rawData = rawDataToString(frame);
    item.parsedData = QStringLiteral("模式=%1, 档位=%2, 故障=%3, 电压=%4V, SOC=%5%%, Cnt=%6, Cks=%7")
                          .arg(vehModeToString(stat.vehModeStat))
                          .arg(gearToString(stat.gearStat))
                          .arg(vehFaultToString(stat.vehFault))
                          .arg(stat.battUdc)
                          .arg(stat.battSOC)
                          .arg(stat.cnt)
                          .arg(stat.cks);
    return item;
}

CanFrameItem makeStrStatFrameItem(const VCI_CAN_OBJ &frame, const StrStat &stat)
{
    CanFrameItem item;
    item.direction = QStringLiteral("接收");
    item.frameId = frameIdToString(frame.ID);
    item.frameType = frameTypeToString(frame);
    item.frameFormat = frameFormatToString(frame);
    item.rawData = rawDataToString(frame);
    item.parsedData = QStringLiteral("转角=%1deg, 转速=%2deg/s, 模式=%3, 故障=%4, Cnt=%5, Cks=%6")
                          .arg(stat.strAngAct)
                          .arg(stat.strAngRateAct)
                          .arg(strModeToString(stat.strModeStat))
                          .arg(strFaultToString(stat.strFault))
                          .arg(stat.cnt)
                          .arg(stat.cks);
    return item;
}

CanFrameItem makeAccStatFrameItem(const VCI_CAN_OBJ &frame, const AccStat &stat)
{
    CanFrameItem item;
    item.direction = QStringLiteral("接收");
    item.frameId = frameIdToString(frame.ID);
    item.frameType = frameTypeToString(frame);
    item.frameFormat = frameFormatToString(frame);
    item.rawData = rawDataToString(frame);
    item.parsedData = QStringLiteral("模式=%1, 故障=%2, 车速=%3m/s, 电机转速=%4rpm, Cnt=%5, Cks=%6")
                          .arg(accModeToString(stat.accModeStat))
                          .arg(accFaultToString(stat.accFault))
                          .arg(QString::number(stat.vehSpdAct * 0.01, 'f', 2))
                          .arg(stat.motoSpdAct)
                          .arg(stat.cnt)
                          .arg(stat.cks);
    return item;
}

CanFrameItem makeBrkStatFrameItem(const VCI_CAN_OBJ &frame, const BrkStat &stat)
{
    CanFrameItem item;
    item.direction = QStringLiteral("接收");
    item.frameId = frameIdToString(frame.ID);
    item.frameType = frameTypeToString(frame);
    item.frameFormat = frameFormatToString(frame);
    item.rawData = rawDataToString(frame);
    item.parsedData = QStringLiteral("模式=%1, 最大压力反馈=%2bar, 实际压力=%3bar, 故障=%4, 制动灯=%5, Cnt=%6, Cks=%7")
                          .arg(brkModeToString(stat.brkModeStat))
                          .arg(stat.brkPreMaxFB)
                          .arg(stat.brkPreAct)
                          .arg(brkFaultToString(stat.brkFault))
                          .arg(brkLightToString(stat.brkLightStat))
                          .arg(stat.cnt)
                          .arg(stat.cks);
    return item;
}

CanFrameItem makeLightStatFrameItem(const VCI_CAN_OBJ &frame, const LightStat &stat)
{
    CanFrameItem item;
    item.direction = QStringLiteral("接收");
    item.frameId = frameIdToString(frame.ID);
    item.frameType = frameTypeToString(frame);
    item.frameFormat = frameFormatToString(frame);
    item.rawData = rawDataToString(frame);
    item.parsedData = QStringLiteral("转向灯=%1, 大灯=%2, 喇叭=%3, Cnt=%4, Cks=%5")
                          .arg(turnLightToString(stat.turnLightStat))
                          .arg(beamLightToString(stat.beamLightStat))
                          .arg(hornStatToString(stat.hornStat))
                          .arg(stat.cnt)
                          .arg(stat.cks);
    return item;
}

QByteArray packVehCtrlCmd(VehCtrlCmd &cmd)
{
    QByteArray frame(8, 0);
    quint8 *d = reinterpret_cast<quint8*>(frame.data());

    setMotorolaSignal(d, 0,  2, cmd.vehModeCtrl);
    setMotorolaSignal(d, 2,  2, cmd.gearCtrl);
    setMotorolaSignal(d, 16, 1, cmd.turnLightEPBMode);
    setMotorolaSignal(d, 48, 8, cmd.cnt);
    setMotorolaSignal(d, 56, 8, cmd.cks);

    return frame;
}

QByteArray packStrCtrlCmd(StrCtrlCmd &cmd)
{
    QByteArray frame(8, 0);
    quint8 *d = reinterpret_cast<quint8*>(frame.data());

    setMotorolaSignal(d, 0,  1,  cmd.strCtrlEna);
    setMotorolaSignal(d, 16,  16, cmd.strAngTar);
    setMotorolaSignal(d, 40, 12, cmd.strAngRateTar);
    setMotorolaSignal(d, 48, 8,  cmd.cnt);
    setMotorolaSignal(d, 56, 8,  cmd.cks);

    return frame;
}

QByteArray packAccCtrlCmd(AccCtrlCmd &cmd)
{
    QByteArray frame(8, 0);
    quint8 *d = reinterpret_cast<quint8*>(frame.data());

    setMotorolaSignal(d, 2,  1,  cmd.accCtrlEna);
    setMotorolaSignal(d, 40, 16, cmd.motoSpdTar);
    setMotorolaSignal(d, 48, 8,  cmd.cnt);
    setMotorolaSignal(d, 56, 8,  cmd.cks);

    return frame;
}

QByteArray packBrkCtrlCmd(BrkCtrlCmd &cmd)
{
    QByteArray frame(8, 0);
    quint8 *d = reinterpret_cast<quint8*>(frame.data());

    setMotorolaSignal(d, 0,  1, cmd.brkCtrlEna);
    setMotorolaSignal(d, 32,  8, cmd.brkPreMax);
    setMotorolaSignal(d, 40, 8, cmd.brkPreTar);
    setMotorolaSignal(d, 48, 8, cmd.cnt);
    setMotorolaSignal(d, 56, 8, cmd.cks);

    return frame;
}

QByteArray packLightCtrlCmd(LightCtrlCmd &cmd)
{
    QByteArray frame(8, 0);
    quint8 *d = reinterpret_cast<quint8*>(frame.data());

    setMotorolaSignal(d, 0,  2, cmd.turnLightCtrl);
    setMotorolaSignal(d, 2,  2, cmd.beamLightCtrl);
    setMotorolaSignal(d, 5,  1, cmd.hornCtrl);
    setMotorolaSignal(d, 48, 8, cmd.cnt);
    setMotorolaSignal(d, 56, 8, cmd.cks);

    return frame;
}

static inline int motorolaBitToPhysicalBit(int startBit, int bitOffset)
{
    const int startByte = startBit / 8;
    const int startInByte = startBit % 8;

    const int logical = startInByte + bitOffset;

    // 在当前项目协议里，跨字节时按 byte 递增
    const int byteIndex = startByte + logical / 8;
    const int bitIndex  = logical % 8;

    return byteIndex * 8 + bitIndex;
}

static int motorolaLsbBitToPhysicalBit(int startBit, int offset)
{
    int physicalBit = startBit;

    for (int i = 0; i < offset; ++i)
    {
        if ((physicalBit % 8) == 7)
        {
            // 当前字节走到 bit7，下一位跳到前一个字节的 bit0
            physicalBit -= 15;
        }
        else
        {
            // 同一字节内，往更高 bit 走
            physicalBit += 1;
        }
    }

    return physicalBit;
}

void setMotorolaSignal(quint8 *data, int startBit, int bitLen, quint64 value)
{
    if (!data || bitLen <= 0 || bitLen > 64)
        return;

    for (int i = 0; i < bitLen; ++i)
    {
        const int physicalBit = motorolaLsbBitToPhysicalBit(startBit, i);
        const int byteIndex   = physicalBit / 8;
        const int bitIndex    = physicalBit % 8;

        const quint8 bit = static_cast<quint8>((value >> i) & 0x01);

        if (bit)
            data[byteIndex] |= static_cast<quint8>(1u << bitIndex);
        else
            data[byteIndex] &= static_cast<quint8>(~(1u << bitIndex));
    }
}

uint16_t steerConvert(int value)
{
    if (value <= 0)
    {
        // 👉 左转：0 ~ -540 → 0 ~ 200
        return static_cast<uint16_t>((-value) * 200 / 540);
    }
    else
    {
        // 👉 右转：0 ~ 540 → 65535 ~ 65335
        int tmp = value * 200 / 540;
        return static_cast<uint16_t>(65535 - tmp);
    }
}
