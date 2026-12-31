#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "lightitemwidget.h"
#include "gaugewithslider.h"
#include <QTimer>
#include <QPushButton>
#include <QComboBox>
#include "steeringwheelwithslider.h"
#include "common.h"
#include <QButtonGroup>
#include <QCheckBox>
#include "canframetablemodel.h"
#include "errortablemodel.h"
#include <QThread>
#include "canworker.h"
#include <QToolButton>
#include <QMouseEvent>
#include "HexInputFilter.h"
#include <QTableView>
#include <QScrollBar>

struct ComboGroup
{
    QComboBox* a;
    QComboBox* b;
    QComboBox* c;
};

struct ButtonGroup
{
    QPushButton* a;
    QPushButton* b;
    QPushButton* c;
};
QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    void initUI();
    void initTittleBar();
    void initPageButtons();
    void syncComboGroup(int groupIndex, QComboBox* changedBox, int index); // 让设备启动中的combobox联动
    void initGearButtons();
    void initChassisCtrl();
    void initSpeedWheel(GaugeWithSlider *speed, double minV, double maxV, double step, int minorTicks, const QString &title,const QString &unit);
    void initLight();
    void initCanThread();
    void initTableview();
    void initErrorTableview();
    void initBiaodingPage();

private:
    bool toggleCanDevice();
    void updateConnectButtons();
    void updateGearButtons();
    void setGroupState(const QVector<QPushButton*>& group, GearState state);
    void onMainGroupStateChanged(GearState state);
    // 驾驶模式
    void initModeCheckBox();
    // 方向盘
    void initSteeringWheels();
    // 制动
    void initGaugeGroups();
    // 速度
    void initSpeedGaugeGroups();
    // 电压电量
    void initBattery();

private:
    // 通过解码的一些设置
    void setWorkMode(ControlMode mode);
    void setExclusivePair(QCheckBox *autoBox, QCheckBox *yaokongBox, bool isAuto);
    void setGear(GearState state);
    void setSteeringAngle(double angle);
    void setGaugeValue(double value);
    void setSpeedGaugeValue(double value);
    void setMainTurnLightState(TurnLightState state);
    void setMainBeamLightState(BeamLightState state);
    void setCmdTurnLightState(TurnLightState state);
    void setCmdBeamLightState(BeamLightState state);
    void setCmdBrakeLight(bool on);
    void setBattery(double voltage, double battery); // 电压 电量

    void checkResizeDirection(const QPoint &cursorPos);
    void updateCursorShape(const QPoint &pos);
    void resizeWindow(const QPoint &delta);

    void enableMouseTrackingForAll(QWidget *parent);

    HexInputFilter* setupHexInput(QLineEdit *lineEdit, int maxBytes);
    bool isDataLengthValid(QLineEdit *lineEdit, QComboBox *comboBox); // 判断长度是否一致

    void setupAutoScroll(QTableView *view, bool *autoScrollFlag);
    void updatePauseButtonText(QPushButton *button, bool autoScrollEnabled);
    void scrollViewToBottom(QTableView *view);
    QTableView* currentFrameView() const;
    void bindFrameModelToCurrentView();
    void setCanTableColumnWidth(QTableView *view);
private slots:
    void onControlButtonClicked();   // 三个按钮共用一个槽函数
    void onAnyConnectButtonClicked();
    void UpdateVehStat(VehStat stat);
    void UpdateStrStat(StrStat stat);
    void UpdateAccStat(AccStat stat);
    void UpdateBrkStat(BrkStat stat);
    void UpdateLightStat(LightStat stat);
    void onFrameItemReady(CanFrameItem item);
    void toggleHeart();
    void clearTableview();
    void exportDataView();
    void sendCmdCtrlData2Dev();
    void sendBiaodingData2Dev();
    void on_checkBox_checkStateChanged(const Qt::CheckState &arg1);

    void on_pushButton_clicked();

    void on_btn_clearErrorView_clicked();

    void on_btn_exportErrorView_clicked();

    void on_btn_setBrkPreMax_clicked();

    void on_comboBox_dataLen_cmdCtrl_currentIndexChanged(int index);

    void on_comboBox_dataLen_biaoding_currentIndexChanged(int index);

    void on_pushButton_send_biaoding_clicked();



    void on_pushButton_send_cmdCtrl_clicked();

    void on_btn_pause_clicked();

    void on_btn_pause_cmdCtrl_clicked();

    void on_btn_pause_biaoding_clicked();
    void onParseCheckBoxToggled(bool checked);

    void on_btn_xcbiaoding_clicked();

    void on_btn_lwbiaoding_clicked();

    void on_btn_setMaxSpeed_clicked();
    void onComDocClicked();

    void on_btn_motorBiaoding_clicked();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

signals:
    void sigSendHeartFrame(QByteArray data);
    void sigOpenCanDevice(int deviceType, int deviceIndex, int baudRate, int canIndex, int mode);
    void sigCloseCanDevice();

    void sigStartReceive();
    void sigStopReceive();

    void sigStartHeart();
    void sigStopHeart();

    void sigUpdateVehCtrlCmd(VehCtrlCmd cmd);
    void sigSendStrCtrlOnce(StrCtrlCmd cmd);
    void sigSendAccCtrlOnce(AccCtrlCmd cmd);
    void sigSendBrkCtrlOnce(BrkCtrlCmd cmd);
    void sigSendLightCtrlOnce(LightCtrlCmd cmd);
    void sendCanFrame(const VCI_CAN_OBJ &data);

private:
    Ui::MainWindow *ui;
    QButtonGroup *m_pageButtonGroup = nullptr;
    QToolButton *minButton;
    QToolButton *maxButton;
    QToolButton *closeButton;
    QPoint lastMousePos;
    bool mousePressed = false;
    bool isDragging = false;  // 是否正在拖动
    QRect normalGeometry;  // 记录窗口还原前的位置
    bool isResizing = false;         // 是否正在调整窗口大小
    int resizingDirection = 0;       // 当前调整窗口的方向
    Qt::Edges resizeDirection;

    QThread   *m_canIoThread = nullptr;
    CANWorker *m_canWorker = nullptr;
    bool mconnect=false;

    VCI_CAN_OBJ heartData;

    QVector<ComboGroup> m_comboGroups;

    bool m_updatingLightState = false;


    // 挡位
    QVector<QPushButton*> m_group_main;
    QVector<QPushButton*> m_group_cmd;
    QVector<QPushButton*> m_group_biaoding;
    GearState m_mainState = GearState::Unknown;
    GearState m_slaveState = GearState::Unknown;
    QButtonGroup* m_mainGroup = nullptr;
    int m_currentIndex = -1;   // 0=R,1=N,2=D

    // 方向盘
    QVector<SteeringWheelWithSlider*> m_steeringWheels;
    int m_steeringMasterIndex = 0;

    // 制动
    QVector<GaugeWithSlider*> m_gauges;
    int m_gaugeMasterIndex = 0;
    // 速度
    QVector<GaugeWithSlider*> m_speedGauges;
    int m_speedGaugeMasterIndex = 0;

    // 灯光
    TurnLightState m_mainTurnLightState = TurnLightState::Off;
    BeamLightState m_mainBeamLightState = BeamLightState::Off;

    // 数据
    CanFrameTableModel *m_frameModel = nullptr;
    bool m_autoScrollMain = true;
    bool m_autoScrollCmdCtrl = true;
    bool m_autoScrollBiaoding = true;
    int m_frameIndex = 1;
    ErrorTableModel *m_errorModel = nullptr;

    HexInputFilter* dataFilter_cmdCtrl;
    HexInputFilter* dataFilter_biaoding;
    QTimer *cmdCtrlTimer;
    int cmdCtrlSendTimes; // 发送次数
    int cmdCtrlCurrentTimes = 0; // 发送次数
    VCI_CAN_OBJ cmdCtrlSendData;
    QTimer *biaodingTimer;
    int biaodingSendTimes; // 发送次数
    int biaodingCurrentTimes = 0; // 发送次数
    VCI_CAN_OBJ biaodingSendData;


    // 当前状态
    VehCtrlCmd vehCtrlCmd;
    StrCtrlCmd strCtrlCmd;
    AccCtrlCmd accCtrlCmd;
    BrkCtrlCmd brkCtrlCmd;
    LightCtrlCmd lightCtrlCmd;
};
#endif // MAINWINDOW_H
