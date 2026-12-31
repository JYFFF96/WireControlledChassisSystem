#ifndef COMMON_H
#define COMMON_H
#include <QtTypes>
#include "ControlCAN.h"
#include <qobject.h>


struct CanFrameItem
{
    int index = 0;
    QString direction;
    QString frameId;
    QString frameType;
    QString frameFormat;
    QString rawData;
    QString parsedData;
};

struct ErrorRow
{
    QString signalName;   // 信号名称
    QString signalDesc;   // 信号描述
    bool    isFault = false; // 是否故障
    QString signalValue;  // 信号值
    QString valueDesc;    // 信号值描述
};

enum class ControlMode
{
    Auto = 3,
    YaoKong = 1
};

enum GearState
{
    N = 0,
    D,
    R,
    P,
    Unknown
};

// 灯光
enum class TurnLightState : quint8
{
    Off    = 0,
    Left   = 1,
    Right  = 2,
    Hazard = 3
};

enum class BeamLightState : quint8
{
    Off     = 0,
    LowBeam = 1,
    HighBeam= 2
};

struct VehStat
{
    quint8 vehModeStat;
    quint8 gearStat;
    quint8 vehFault;

    quint16 battUdc;
    quint16 battSOC;

    quint8 cnt;
    quint8 cks;
};
struct StrStat1
{
    quint16 strAngActRaw = 0;   // 原始值，例如 0xFF38 = 65336
    qint16  strAngAct    = 0;   // 业务值，例如 -200 表示右转200

    quint16 strAngRateAct = 0;
    quint8  strModeStat   = 0;
    quint8  strFault      = 0;
    quint8  cnt           = 0;
    quint8  cks           = 0;

    bool    valid         = false;
};
struct StrStat
{
    quint16 strAngAct;      // 方向盘角度
    quint16 strAngRateAct;  // 方向盘转速（12bit）

    quint8 strModeStat;
    quint8 strFault;

    quint8 cnt;
    quint8 cks;
};

struct AccStat
{
    quint8 accModeStat = 0;
    quint8 accFault = 0;

    quint16 vehSpdAct = 0;   // 原始值，物理值 = raw * 0.01 m/s
    quint16 motoSpdAct = 0;  // rpm

    quint8 cnt = 0;
    quint8 cks = 0;
};

struct BrkStat
{
    quint8 brkModeStat = 0;
    quint8 brkPreMaxFB = 0;
    quint8 brkPreAct = 0;
    quint8 brkFault = 0;
    quint8 brkLightStat = 0;

    quint8 cnt = 0;
    quint8 cks = 0;
};

struct LightStat
{
    quint8 turnLightStat = 0;
    quint8 beamLightStat = 0;
    quint8 hornStat = 0;

    quint8 cnt = 0;
    quint8 cks = 0;
};

struct VehCtrlCmd
{
    quint8 vehModeCtrl = 0x3;  // 整车工作模式
    quint8 gearCtrl = 1;               // 档位控制

    quint8 turnLightEPBMode = 1; // 0:普通 1:EPB

    quint8 cnt = 0;
    quint8 cks = 0;
};

struct StrCtrlCmd
{
    quint8 strCtrlEna = 0x1;   // 0:禁止 1:使能

    quint16 strAngTar = 0;        // 目标方向盘转角（协议原始值）
    quint16 strAngRateTar = 0;    // 目标方向盘转速（12bit，用16bit承载）

    quint8 cnt = 0;
    quint8 cks = 0;
};

struct AccCtrlCmd
{
    quint8 accCtrlEna = 1;   // 0:禁止 1:使能

    quint16 motoSpdTar = 0;  // 目标电机转速 rpm

    quint8 cnt = 0;
    quint8 cks = 0;
};

struct BrkCtrlCmd
{
    quint8 brkCtrlEna = 1;   // 0:禁止 1:使能

    quint8 brkPreMax = 0;    // 最大压力 bar（10~75）
    quint8 brkPreTar = 0;    // 目标制动压力 bar

    quint8 cnt = 0;
    quint8 cks = 0;
};

struct LightCtrlCmd
{
    quint8 turnLightCtrl = 0; // 0:全关 1:左转 2:右转 3:双闪
    quint8 beamLightCtrl = 0; // 0:全关 1:近光灯 2:远光灯
    quint8 hornCtrl = 0;       // 0:关 1:开

    // 0x14A 协议中 CNT/CKS 均标记为“未启用”，保持为 0。
    quint8 cnt = 0;
    quint8 cks = 0;
};

VehStat parseVehStat(const VCI_CAN_OBJ &frame);
StrStat parseStrStat(const VCI_CAN_OBJ &frame);
AccStat parseAccStat(const VCI_CAN_OBJ &frame);
BrkStat parseBrkStat(const VCI_CAN_OBJ &frame);
LightStat parseLightStat(const VCI_CAN_OBJ &frame);

QByteArray packVehCtrlCmd(VehCtrlCmd &cmd);
QByteArray packStrCtrlCmd(StrCtrlCmd &cmd);
QByteArray packAccCtrlCmd(AccCtrlCmd &cmd);
QByteArray packBrkCtrlCmd(BrkCtrlCmd &cmd);
QByteArray packLightCtrlCmd(LightCtrlCmd &cmd);
// 转文本
QString gearToString(quint8 gear);
QString vehModeToString(quint8 mode);
QString vehFaultToString(quint8 fault);
QString strModeToString(quint8 mode);
QString strFaultToString(quint8 fault);
QString accModeToString(quint8 mode);
QString accFaultToString(quint8 fault);
QString brkModeToString(quint8 mode);
QString brkFaultToString(quint8 fault);
QString brkLightToString(quint8 state);
QString turnLightToString(quint8 state);
QString beamLightToString(quint8 state);
QString hornStatToString(quint8 state);

// 通用辅助
QString frameIdToString(UINT id);
QString frameTypeToString(const VCI_CAN_OBJ &frame);
QString frameFormatToString(const VCI_CAN_OBJ &frame);
QString rawDataToString(const VCI_CAN_OBJ &frame);

// 各报文转表格项
CanFrameItem makeVehStatFrameItem(const VCI_CAN_OBJ &frame, const VehStat &stat);
CanFrameItem makeStrStatFrameItem(const VCI_CAN_OBJ &frame, const StrStat &stat);
CanFrameItem makeAccStatFrameItem(const VCI_CAN_OBJ &frame, const AccStat &stat);
CanFrameItem makeBrkStatFrameItem(const VCI_CAN_OBJ &frame, const BrkStat &stat);
CanFrameItem makeLightStatFrameItem(const VCI_CAN_OBJ &frame, const LightStat &stat);

void setMotorolaSignal(quint8 *data, int startBit, int bitLen, quint64 value);
uint16_t steerConvert(int value);

Q_DECLARE_METATYPE(VehStat)
Q_DECLARE_METATYPE(StrStat)
Q_DECLARE_METATYPE(AccStat)
Q_DECLARE_METATYPE(BrkStat)
Q_DECLARE_METATYPE(LightStat)
Q_DECLARE_METATYPE(CanFrameItem)
#endif // COMMON_H
