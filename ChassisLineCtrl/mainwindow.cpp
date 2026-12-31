#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QButtonGroup>
#include <QIntValidator>
#include <QDateTime>
#include <QFileDialog>
#include <QDesktopServices>
#include <QProcess>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QBoxLayout>

static bool sending = false;
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    initUI();
    initTittleBar();
    initModeCheckBox();
    initCanThread();
    // 挡位控制
    initGearButtons();
    initSteeringWheels(); // 转向
    initChassisCtrl(); // 制动压力 和 电机转速
    initLight();
    initTableview();
    initErrorTableview();
    initBiaodingPage();

    enableMouseTrackingForAll(this);
    // setStyleSheet("border: 1px solid red;");
    ui->stackedWidget->setCurrentWidget(ui->page_GUICtrl);
    this->showMaximized();
}

MainWindow::~MainWindow()
{
    if (m_canWorker)
    {
        disconnect(m_canWorker, nullptr, this, nullptr);
        disconnect(this, nullptr, m_canWorker, nullptr);

        QMetaObject::invokeMethod(m_canWorker, "stopHeart", Qt::BlockingQueuedConnection);
        QMetaObject::invokeMethod(m_canWorker, "stopReceive", Qt::BlockingQueuedConnection);
        QMetaObject::invokeMethod(m_canWorker, "closeDevice", Qt::BlockingQueuedConnection);
    }

    if (m_canIoThread)
    {
        m_canIoThread->quit();
        m_canIoThread->wait();
    }

    delete ui;
}

void MainWindow::initUI()
{
    // 设备启动 做同步变化
    m_comboGroups = {
        {ui->comboBox_devType, ui->comboBox_devType_cmdCtrl, ui->comboBox_devType_biaoding},
        {ui->comboBox_devIndex, ui->comboBox_devIndex_cmdCtrl, ui->comboBox_devIndex_biaoding},
        {ui->comboBox_canIndex, ui->comboBox_canIndex_cmdCtrl, ui->comboBox_canIndex_biaoding},
        {ui->comboBox_baud, ui->comboBox_baud_cmdCtrl, ui->comboBox_baud_biaoding},
        {ui->comboBox_mode, ui->comboBox_mode_cmdCtrl, ui->comboBox_mode_biaoding}
    };
    for (int i = 0; i < m_comboGroups.size(); ++i)
    {
        ComboGroup &group = m_comboGroups[i];

        auto bindCombo = [this, i](QComboBox* box)
        {
            connect(box, QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this, [this, i, box](int index)
                    {
                        syncComboGroup(i, box, index);
                    });
        };

        bindCombo(group.a);
        bindCombo(group.b);
        bindCombo(group.c);
    }
    connect(ui->btn_connectDev,   &QPushButton::clicked,
            this, &MainWindow::onAnyConnectButtonClicked);

    connect(ui->btn_connectDev_cmdCtrl, &QPushButton::clicked,
            this, &MainWindow::onAnyConnectButtonClicked);

    connect(ui->btn_connectDev_biaoding, &QPushButton::clicked,
            this, &MainWindow::onAnyConnectButtonClicked);

    // 将灯光控制区放在底盘仪表下方，并让两块主要控制区共同吸收多余高度。
    // 上方设备、电池、工作模式和挡位保持内容所需高度；
    // 底盘仪表与灯光卡片按 3:2 的比例纵向扩展，避免空白堆积在底部。
    QGridLayout *pageLayout = qobject_cast<QGridLayout *>(ui->page_GUICtrl->layout());
    QVBoxLayout *mainPanelLayout = qobject_cast<QVBoxLayout *>(ui->widget_3->layout());
    if (pageLayout && mainPanelLayout)
    {
        pageLayout->removeWidget(ui->widget_6);
        pageLayout->removeWidget(ui->wgt_connet);
        pageLayout->addWidget(ui->wgt_connet, 0, 0, 2, 1);

        // 清理之前尝试布局时可能遗留的空白 spacer。
        for (int i = mainPanelLayout->count() - 1; i >= 0; --i)
        {
            QLayoutItem *item = mainPanelLayout->itemAt(i);
            if (item && item->spacerItem())
                delete mainPanelLayout->takeAt(i);
        }

        mainPanelLayout->addWidget(ui->widget_6);

        // 纵向空间分配：前四个基础信息区不拉伸，仪表区和灯光区按 3:2 扩展。
        for (int i = 0; i < mainPanelLayout->count(); ++i)
            mainPanelLayout->setStretch(i, (i == 4) ? 3 : ((i == 5) ? 2 : 0));

        ui->wgt_connet->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->widget_3->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->widget_6->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->widget_cmdCtrl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    // 仪表卡片横向三等分，纵向允许随仪表区域一起扩展。
    const QList<QWidget *> dashboardCards = {
        ui->wgt_steeringWheel,
        ui->wgt_zdxc,
        ui->wgt_speed
    };
    for (QWidget *card : dashboardCards)
    {
        if (!card)
            continue;

        QSizePolicy policy = card->sizePolicy();
        policy.setHorizontalPolicy(QSizePolicy::Expanding);
        policy.setVerticalPolicy(QSizePolicy::Expanding);
        card->setSizePolicy(policy);
        card->setMaximumHeight(QWIDGETSIZE_MAX);
    }

    // 线控模式页：将灯光状态区并入左侧主控制列，避免独立占据第二行。
    QGridLayout *cmdPageLayout =
            qobject_cast<QGridLayout *>(ui->page_cmdCtrl->layout());
    QVBoxLayout *cmdLeftLayout =
            qobject_cast<QVBoxLayout *>(ui->widget_4->layout());
    if (cmdPageLayout && cmdLeftLayout)
    {
        cmdPageLayout->removeWidget(ui->widget_cmdCtrl8);
        cmdPageLayout->removeWidget(ui->widget_4);
        cmdPageLayout->addWidget(ui->widget_4, 0, 0, 2, 1);
        cmdLeftLayout->addWidget(ui->widget_cmdCtrl8);

        ui->widget_4->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->widget_cmdCtrl8->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

        QWidget *cmdDashboardSection = ui->wgt_steeringWheel_cmdCtrl;
        while (cmdDashboardSection &&
               cmdDashboardSection->parentWidget() != ui->widget_4)
            cmdDashboardSection = cmdDashboardSection->parentWidget();

        const int dashboardIndex = cmdDashboardSection
                ? cmdLeftLayout->indexOf(cmdDashboardSection) : -1;
        const int lightsIndex = cmdLeftLayout->indexOf(ui->widget_cmdCtrl8);
        if (dashboardIndex >= 0)
            cmdLeftLayout->setStretch(dashboardIndex, 3);
        if (lightsIndex >= 0)
            cmdLeftLayout->setStretch(lightsIndex, 2);
    }

    // 线控系统标定页：顶部仪表/数据区与底部转向标定区共同利用窗口高度。
    QGridLayout *calibrationPageLayout =
            qobject_cast<QGridLayout *>(ui->page_biaoding->layout());
    QVBoxLayout *calibrationLeftLayout =
            qobject_cast<QVBoxLayout *>(ui->widget_8->layout());
    if (calibrationPageLayout)
    {
        calibrationPageLayout->setRowStretch(0, 3);
        calibrationPageLayout->setRowStretch(1, 2);

        ui->widget_8->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->wgt_dataShow_biaoding->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->widget_cmdCtrl5->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    // 标定页统一为与另外两个页面相同的左右分栏：
    // 左侧放车辆控制与标定操作，右侧数据区贯穿整个页面高度。
    if (calibrationPageLayout)
    {
        QWidget *calibrationControls = new QWidget(ui->page_biaoding);
        calibrationControls->setObjectName("calibrationControlsPanel");
        calibrationControls->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);

        QGridLayout *controlsLayout = new QGridLayout(calibrationControls);
        controlsLayout->setContentsMargins(0, 0, 0, 0);
        controlsLayout->setHorizontalSpacing(6);
        controlsLayout->setVerticalSpacing(6);

        calibrationPageLayout->removeWidget(ui->widget_8);
        calibrationPageLayout->removeWidget(ui->wgt_dataShow_biaoding);
        calibrationPageLayout->removeWidget(ui->widget_cmdCtrl5);
        calibrationPageLayout->removeWidget(ui->widget_biaoding0);
        calibrationPageLayout->removeWidget(ui->widget_biaoding1);

        controlsLayout->addWidget(ui->widget_cmdCtrl5, 0, 0);
        controlsLayout->addWidget(ui->widget_biaoding0, 0, 1);
        controlsLayout->addWidget(ui->widget_biaoding1, 1, 0, 1, 2);
        controlsLayout->setColumnStretch(0, 1);
        controlsLayout->setColumnStretch(1, 1);
        controlsLayout->setRowStretch(0, 1);
        controlsLayout->setRowStretch(1, 1);

        calibrationPageLayout->addWidget(ui->widget_8, 0, 0);
        calibrationPageLayout->addWidget(calibrationControls, 1, 0);
        calibrationPageLayout->addWidget(ui->wgt_dataShow_biaoding, 0, 1, 2, 1);
        calibrationPageLayout->setColumnStretch(0, 1);
        calibrationPageLayout->setColumnStretch(1, 1);
        calibrationPageLayout->setRowStretch(0, 3);
        calibrationPageLayout->setRowStretch(1, 2);

        ui->widget_8->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->wgt_dataShow_biaoding->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->widget_cmdCtrl5->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->widget_biaoding0->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->widget_biaoding1->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    if (calibrationLeftLayout)
    {
        ui->wgt_connet_biaoding->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Preferred);
        ui->widget_cmdCtrl0->setSizePolicy(
                    QSizePolicy::Expanding, QSizePolicy::Expanding);

        const int connectionIndex =
                calibrationLeftLayout->indexOf(ui->wgt_connet_biaoding);
        const int dashboardIndex =
                calibrationLeftLayout->indexOf(ui->widget_cmdCtrl0);
        if (connectionIndex >= 0)
            calibrationLeftLayout->setStretch(connectionIndex, 0);
        if (dashboardIndex >= 0)
            calibrationLeftLayout->setStretch(dashboardIndex, 1);
    }

    // 三个页面的仪表卡片统一允许纵向扩展，防止最大化后仪表仍停留在固定高度。
    const QList<QWidget *> allDashboardCards = {
        ui->wgt_steeringWheel, ui->wgt_zdxc, ui->wgt_speed,
        ui->wgt_steeringWheel_cmdCtrl, ui->wgt_zdxc_cmdCtrl, ui->wgt_speed_cmdCtrl,
        ui->wgt_steeringWheel_biaoding, ui->wgt_zdxc_biaoding, ui->wgt_speed_biaoding
    };
    for (QWidget *card : allDashboardCards)
    {
        if (!card)
            continue;

        QSizePolicy policy = card->sizePolicy();
        policy.setHorizontalPolicy(QSizePolicy::Expanding);
        policy.setVerticalPolicy(QSizePolicy::Expanding);
        card->setSizePolicy(policy);
        card->setMaximumHeight(QWIDGETSIZE_MAX);
    }
}

void MainWindow::initTittleBar()
{
    QIcon icon(":/images/logo.png");
    this->setWindowIcon(icon);
    this->setWindowFlags(Qt::FramelessWindowHint); // 隐藏标题栏
    // this->setAttribute(Qt::WA_TranslucentBackground);
    initPageButtons();

    // 顶部导航栏使用 .ui 中已经存在的布局。
    // 原实现又创建了一个 QHBoxLayout 并嵌套到旧布局中，容易造成
    // 顶部区域 sizeHint 异常，在高分辨率/高 DPI 屏幕上出现大块留白。
    ui->wgt_top->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui->wgt_top->setMinimumHeight(52);
    ui->wgt_top->setMaximumHeight(60);

    QHBoxLayout *layout = qobject_cast<QHBoxLayout *>(ui->wgt_top->layout());
    if (!layout) {
        layout = new QHBoxLayout(ui->wgt_top);
    }
    layout->setContentsMargins(10, 4, 0, 4);
    layout->setSpacing(5);

    minButton = new QToolButton(ui->wgt_top);
    maxButton = new QToolButton(ui->wgt_top);
    closeButton = new QToolButton(ui->wgt_top);

    // 设置按钮大小
    minButton->setFixedSize(40, 30);
    maxButton->setFixedSize(40, 30);
    closeButton->setFixedSize(40, 30);
    minButton->setIconSize(QSize(15, 15));
    maxButton->setIconSize(QSize(15, 15));
    closeButton->setIconSize(QSize(15, 15));

    // 设置图标
    minButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarMinButton));
    maxButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarNormalButton));
    closeButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));

    // 按钮样式
    QString minButtonStyle =(
        "QToolButton { background: transparent; border: none; color: white; padding-bottom: 10px; qproperty-alignment: AlignCenter; }"
        "QToolButton:hover { background: rgba(255, 255, 255, 0.2); }"
        "QToolButton:pressed { background: rgba(255, 255, 255, 0.1); }"
        );
    QString minMaxButtonStyle =
        "QToolButton { background: transparent; border: none; color: white; padding: 0px; }"
        "QToolButton:hover { background: rgba(255, 255, 255, 0.2); }"
        "QToolButton:pressed { background: rgba(255, 255, 255, 0.1); }"; // 点击时变暗一点点

    // 关闭按钮样式（默认透明，悬停红色，点击更深红色）
    QString closeButtonStyle =
        "QToolButton { background: transparent; border: none; color: white; padding: 0px; }"
        "QToolButton:hover { background: red; }"
        "QToolButton:pressed { background: darkred; }"; // 点击时变为深红色
    minButton->setStyleSheet(minButtonStyle);
    maxButton->setStyleSheet(minMaxButtonStyle);
    closeButton->setStyleSheet(closeButtonStyle);

    // 绑定按钮事件
    connect(minButton, &QToolButton::clicked, this, &QMainWindow::showMinimized);
    connect(maxButton, &QToolButton::clicked, this, [=]() {
        if (isMaximized()) {
            showNormal();
            maxButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarMaxButton));
        } else {
            showMaximized();
            maxButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarNormalButton));
        }
    });
    connect(closeButton, &QToolButton::clicked, this, &QMainWindow::close);
    // .ui 中的水平弹簧会把窗口控制按钮推到最右侧。
    // 直接添加到原布局，避免重复嵌套布局。
    layout->addWidget(minButton);
    layout->addWidget(maxButton);
    layout->addWidget(closeButton);
}

void MainWindow::initPageButtons()
{
    m_pageButtonGroup = new QButtonGroup(this);
    m_pageButtonGroup->setExclusive(true);

    // 1. 三个按钮设为可选中
    ui->btn_GUICtrl->setCheckable(true);
    ui->btn_cmdCtrl->setCheckable(true);
    ui->btn_biaoding->setCheckable(true);

    // 2. 加入按钮组，并绑定 page 索引
    m_pageButtonGroup->addButton(ui->btn_GUICtrl, 0);
    m_pageButtonGroup->addButton(ui->btn_cmdCtrl, 1);
    m_pageButtonGroup->addButton(ui->btn_biaoding, 2);

    // 3. 默认选中第一个
    ui->btn_GUICtrl->setChecked(true);
    ui->stackedWidget->setCurrentIndex(0);

    // 4. 按钮组点击后联动 stackedWidget
    connect(m_pageButtonGroup, &QButtonGroup::idClicked,
            this, [this](int id)
            {
                if (ui->stackedWidget->currentIndex() == id)
                    return;

                // 这里可以放每个页面切换时要执行的业务
                switch (id)
                {
                case 0:
                    ui->stackedWidget->setCurrentWidget(ui->page_GUICtrl);
                    break;
                case 1:
                    ui->stackedWidget->setCurrentWidget(ui->page_cmdCtrl);
                    break;
                case 2:
                    ui->stackedWidget->setCurrentWidget(ui->page_biaoding);
                    break;
                default:
                    break;
                }
                bindFrameModelToCurrentView();
            });

    // 5. 应用样式
    const QString pageBtnQss = R"(
QPushButton {
    border: none;
    color: #808080;   /* 默认：灰色 */
    background: transparent;
    border-image: url(:/images/Top_button_default.png);
}

/* 鼠标悬停（未选中） */
QPushButton:hover:!checked {
    color: #B0B0B0;   /* 稍亮一点灰 */
    border-image: url(:/images/Top_button_cancel.png);
}

/* 选中状态 */
QPushButton:checked {
    color: white;     /* ⭐关键：选中白色 */
    border-image: url(:/images/Top_button_checked.png);
}

/* 按下时 */
QPushButton:pressed {
    color: white;
    border-image: url(:/images/Top_button_checked.png);
}
)";

    ui->btn_GUICtrl->setStyleSheet(pageBtnQss);
    ui->btn_cmdCtrl->setStyleSheet(pageBtnQss);
    ui->btn_biaoding->setStyleSheet(pageBtnQss);
}

void MainWindow::syncComboGroup(int groupIndex, QComboBox* changedBox, int index)
{
    if (groupIndex < 0 || groupIndex >= m_comboGroups.size())
        return;

    ComboGroup &group = m_comboGroups[groupIndex];

    QSignalBlocker blocker1(group.a);
    QSignalBlocker blocker2(group.b);
    QSignalBlocker blocker3(group.c);

    if (changedBox != group.a)
        group.a->setCurrentIndex(index);

    if (changedBox != group.b)
        group.b->setCurrentIndex(index);

    if (changedBox != group.c)
        group.c->setCurrentIndex(index);
}

void MainWindow::initGearButtons()
{
    // 分组
    m_group_main = {
        ui->pushButton_N,
        ui->pushButton_D,
        ui->pushButton_R,
        ui->pushButton_P
    };

    m_group_cmd = {
        ui->pushButton_N_cmdCtrl,
        ui->pushButton_D_cmdCtrl,
            ui->pushButton_R_cmdCtrl,
        ui->pushButton_P_cmdCtrl
    };

    m_group_biaoding = {
        ui->pushButton_N_biaoding,
        ui->pushButton_D_biaoding,
        ui->pushButton_R_biaoding,
        ui->pushButton_P_biaoding,
    };

    // 全部设为 checkable
    auto setCheckable = [](const QVector<QPushButton*>& group)
    {
        for (auto btn : group)
            btn->setCheckable(true);
    };

    setCheckable(m_group_main);
    setCheckable(m_group_cmd);
    setCheckable(m_group_biaoding);

    // 只有主组可点击
    for (auto btn : m_group_main) btn->setEnabled(true);
    for (auto btn : m_group_cmd) btn->setEnabled(false);
    for (auto btn : m_group_biaoding) btn->setEnabled(false);

    // 主组互斥
    for (int i = 0; i < m_group_main.size(); ++i) {
        connect(m_group_main[i], &QPushButton::clicked, this, [this, i]() {
            GearState clickedState = static_cast<GearState>(i);

            // 点击已选中的按钮，直接 return
            if (m_mainState == clickedState) {
                return;
            }

            // 切换第1组状态
            m_mainState = clickedState;
            setGroupState(m_group_main, m_mainState);

            // 执行对应业务
            onMainGroupStateChanged(m_mainState);
        });
    }
}

void MainWindow::initChassisCtrl()
{
    // 制动行程
    ui->wgt_zdxc->setScale(0, 75, 15, 4);
    ui->wgt_zdxc_cmdCtrl->setScale(0, 75, 15, 4);
    ui->wgt_zdxc_biaoding->setScale(0, 75, 15, 4);
    initGaugeGroups();
    // 速度
    initSpeedWheel(ui->wgt_speed, 0, 20, 2, 4, "车速", "km/h");
    initSpeedWheel(ui->wgt_speed_cmdCtrl, 0, 20, 2, 4, "车速", "km/h");
    initSpeedWheel(ui->wgt_speed_biaoding, 0, 20, 2, 4, "车速", "km/h");
    initSpeedGaugeGroups();
}

void MainWindow::initSpeedWheel(GaugeWithSlider *speed, double minV, double maxV, double step, int minorTicks, const QString &title, const QString &unit)
{
    speed->setScale(0, 2000, 200, 4);
    speed->setTitleText("电机转速");
    speed->setUnitText("rpm");
}

void MainWindow::initLight()
{
    ui->wgt_turnLeft->initLighting("左转向灯",":/images/turn_left_gray.png",":/images/turn_left_color.png");
    ui->wgt_turnRight->initLighting("右转向灯",":/images/turn_right_gray.png",":/images/turn_right_color.png");
    ui->wgt_lowBeam->initLighting("近光灯",":/images/low_beam_gray.png",":/images/low_beam_color.png");
    ui->wgt_highBeam->initLighting("远光灯",":/images/high_beam_gray.png",":/images/high_beam_color.png");
    ui->wgt_hazardLight->initLighting("危险警示灯",":/images/hazard_light_gray.png",":/images/hazard_light_color.png");

    ui->wgt_turnLeft_cmdCtrl->initLighting("左转向灯",":/images/turn_left_gray.png",":/images/turn_left_color.png");
    ui->wgt_turnRight_cmdCtrl->initLighting("右转向灯",":/images/turn_right_gray.png",":/images/turn_right_color.png");
    ui->wgt_lowBeam_cmdCtrl->initLighting("近光灯",":/images/low_beam_gray.png",":/images/low_beam_color.png");
    ui->wgt_highBeam_cmdCtrl->initLighting("远光灯",":/images/high_beam_gray.png",":/images/high_beam_color.png");
    ui->wgt_hazardLight_cmdCtrl->initLighting("危险警示灯",":/images/hazard_light_gray.png",":/images/hazard_light_color.png");
    ui->wgt_brakeLight->initLighting("制动灯",":/images/brake_light_gray.png",":/images/brake_light_color.png");

    // 不允许点击
    ui->wgt_turnLeft_cmdCtrl->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->wgt_turnRight_cmdCtrl->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->wgt_lowBeam_cmdCtrl->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->wgt_highBeam_cmdCtrl->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->wgt_hazardLight_cmdCtrl->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->wgt_brakeLight->setAttribute(Qt::WA_TransparentForMouseEvents);


    // 左右转向灯开启时闪烁
    ui->wgt_turnLeft->setBlinkEnabled(true);
    ui->wgt_turnRight->setBlinkEnabled(true);
    ui->wgt_hazardLight->setBlinkEnabled(true);
    ui->wgt_turnLeft_cmdCtrl->setBlinkEnabled(true);
    ui->wgt_turnRight_cmdCtrl->setBlinkEnabled(true);
    ui->wgt_hazardLight_cmdCtrl->setBlinkEnabled(true);

    connect(ui->wgt_turnLeft, &LightItemWidget::toggled, this, [this](bool on){
        if (on) {
            setMainTurnLightState(TurnLightState::Left);
            lightCtrlCmd.turnLightCtrl = 1;
        } else if (m_mainTurnLightState == TurnLightState::Left) {
            setMainTurnLightState(TurnLightState::Off);
            lightCtrlCmd.turnLightCtrl = 0;
        }
        emit sigSendLightCtrlOnce(lightCtrlCmd);

        // sendLightCtrlCommand();
    });

    connect(ui->wgt_turnRight, &LightItemWidget::toggled, this, [this](bool on){
        if (on) {
            setMainTurnLightState(TurnLightState::Right);

            lightCtrlCmd.turnLightCtrl = 2;
        } else if (m_mainTurnLightState == TurnLightState::Right) {
            setMainTurnLightState(TurnLightState::Off);

            lightCtrlCmd.turnLightCtrl = 0;
        }
        emit sigSendLightCtrlOnce(lightCtrlCmd);
    });

    connect(ui->wgt_hazardLight, &LightItemWidget::toggled, this, [this](bool on){
        if (on) {
            setMainTurnLightState(TurnLightState::Hazard);
            lightCtrlCmd.turnLightCtrl = 3;
        } else if (m_mainTurnLightState == TurnLightState::Hazard) {
            setMainTurnLightState(TurnLightState::Off);
            lightCtrlCmd.turnLightCtrl = 0;
        }
        emit sigSendLightCtrlOnce(lightCtrlCmd);

        // sendLightCtrlCommand();
    });

    connect(ui->wgt_lowBeam, &LightItemWidget::toggled, this, [this](bool on){
        if (on) {
            setMainBeamLightState(BeamLightState::LowBeam);
            lightCtrlCmd.beamLightCtrl = 1;
        } else if (m_mainBeamLightState == BeamLightState::LowBeam) {
            setMainBeamLightState(BeamLightState::Off);
            lightCtrlCmd.beamLightCtrl = 0;
        }
        emit sigSendLightCtrlOnce(lightCtrlCmd);

        // sendLightCtrlCommand();
    });

    connect(ui->wgt_highBeam, &LightItemWidget::toggled, this, [this](bool on){
        if (on) {
            setMainBeamLightState(BeamLightState::HighBeam);
            lightCtrlCmd.beamLightCtrl = 2;
        } else if (m_mainBeamLightState == BeamLightState::HighBeam) {
            setMainBeamLightState(BeamLightState::Off);
            lightCtrlCmd.beamLightCtrl = 0;
        }
        emit sigSendLightCtrlOnce(lightCtrlCmd);
    });
}

void MainWindow::initCanThread()
{
    qRegisterMetaType<VehStat>("VehStat");
    qRegisterMetaType<StrStat>("StrStat");
    qRegisterMetaType<AccStat>("AccStat");
    qRegisterMetaType<BrkStat>("BrkStat");
    qRegisterMetaType<LightStat>("LightStat");
    qRegisterMetaType<CanFrameItem>("CanFrameItem");
    qRegisterMetaType<VCI_CAN_OBJ>("VCI_CAN_OBJ");

    m_canIoThread = new QThread(this);
    m_canWorker = new CANWorker;

    m_canWorker->moveToThread(m_canIoThread);

    connect(m_canIoThread, &QThread::finished,
            m_canWorker, &QObject::deleteLater);

    connect(this, &MainWindow::sigOpenCanDevice,
            m_canWorker, &CANWorker::openDevice, Qt::QueuedConnection);
    connect(this, &MainWindow::sigCloseCanDevice,
            m_canWorker, &CANWorker::closeDevice, Qt::QueuedConnection);

    connect(this, &MainWindow::sigStartReceive,
            m_canWorker, &CANWorker::startReceive, Qt::QueuedConnection);
    connect(this, &MainWindow::sigStopReceive,
            m_canWorker, &CANWorker::stopReceive, Qt::QueuedConnection);

    connect(this, &MainWindow::sigStartHeart,
            m_canWorker, &CANWorker::startHeart, Qt::QueuedConnection);
    connect(this, &MainWindow::sigStopHeart,
            m_canWorker, &CANWorker::stopHeart, Qt::QueuedConnection);

    connect(this, &MainWindow::sigUpdateVehCtrlCmd,
            m_canWorker, &CANWorker::updateVehCtrlCmd, Qt::QueuedConnection);
    connect(this, &MainWindow::sigSendStrCtrlOnce,
            m_canWorker, &CANWorker::sendStrCtrlOnce, Qt::QueuedConnection);
    connect(this, &MainWindow::sigSendAccCtrlOnce,
            m_canWorker, &CANWorker::sendAccCtrlOnce, Qt::QueuedConnection);
    connect(this, &MainWindow::sigSendBrkCtrlOnce,
            m_canWorker, &CANWorker::sendBrkCtrlOnce, Qt::QueuedConnection);
    connect(this, &MainWindow::sigSendLightCtrlOnce,
            m_canWorker, &CANWorker::sendLightCtrlOnce, Qt::QueuedConnection);
    connect(this, &MainWindow::sendCanFrame,
            m_canWorker, &CANWorker::sendCanFrame, Qt::QueuedConnection);

    connect(m_canWorker, &CANWorker::vehStatUpdated, this, &MainWindow::UpdateVehStat);
    connect(m_canWorker, &CANWorker::strStatUpdated, this, &MainWindow::UpdateStrStat);
    connect(m_canWorker, &CANWorker::accStatUpdated, this, &MainWindow::UpdateAccStat);
    connect(m_canWorker, &CANWorker::brkStatUpdated, this, &MainWindow::UpdateBrkStat);
    connect(m_canWorker, &CANWorker::lightStatUpdated, this, &MainWindow::UpdateLightStat);
    connect(m_canWorker, &CANWorker::frameItemReady, this, &MainWindow::onFrameItemReady, Qt::QueuedConnection);

    connect(m_canWorker, &CANWorker::deviceOpened,
            this, [this](bool ok, const QString &msg)
            {
                if (ok)
                {
                    mconnect = true;
                    updateConnectButtons();

                    emit sigStartReceive();

                    // QMessageBox::information(this, "提示", msg);
                }
                else
                {
                    mconnect = false;
                    updateConnectButtons();

                    ui->btn_heart->setText("开启线控");
                    ui->btn_heart_cmdCtrl->setText("开启线控");
                    ui->btn_heart_biaoding->setText("开启线控");

                    QMessageBox::warning(this, "CAN设备打开失败", "打开设备失败!");
                }
            });

    connect(m_canWorker, &CANWorker::deviceClosed,
            this, [this]()
            {
                mconnect = false;
                updateConnectButtons();
            });

    m_canIoThread->start();

    connect(ui->btn_heart, &QPushButton::clicked, this, &MainWindow::toggleHeart);
    connect(ui->btn_heart_cmdCtrl, &QPushButton::clicked, this, &MainWindow::toggleHeart);
    connect(ui->btn_heart_biaoding, &QPushButton::clicked, this, &MainWindow::toggleHeart);

    connect(ui->btn_saveData, &QPushButton::clicked, this, &MainWindow::exportDataView);
    connect(ui->btn_saveData_cmdCtrl, &QPushButton::clicked, this, &MainWindow::exportDataView);
    connect(ui->btn_saveData_biaoding, &QPushButton::clicked, this, &MainWindow::exportDataView);
}

void MainWindow::initTableview()
{
    m_frameModel = new CanFrameTableModel(this);

    bindFrameModelToCurrentView();

    auto setupView = [](QTableView *view)
    {
        QHeaderView *header = view->horizontalHeader();

        // 初始宽度由代码设置，用户也可以手动拖动
        header->setSectionResizeMode(QHeaderView::Interactive);
        header->setStretchLastSection(false);

        view->setColumnWidth(0, 50);   // 序号
        view->setColumnWidth(1, 56);   // 传输方向
        view->setColumnWidth(2, 44);   // 帧ID
        view->setColumnWidth(3, 44);   // 帧类型
        view->setColumnWidth(4, 44);   // 帧格式
        view->setColumnWidth(5, 149);  // 原始数据
        view->setColumnWidth(6, 538);  // 数据解析

        view->setSelectionBehavior(QAbstractItemView::SelectRows);
        view->setSelectionMode(QAbstractItemView::SingleSelection);
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view->setAlternatingRowColors(false);
        view->verticalHeader()->setVisible(false);

        view->setWordWrap(false);
        view->setTextElideMode(Qt::ElideRight);
        view->setSortingEnabled(false);

        view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    };


    setupView(ui->tableView);
    setupView(ui->tableView_biaoding);
    setupView(ui->tableView_cmdCtrl);

    connect(ui->btn_clearTable, &QPushButton::clicked, this, &MainWindow::clearTableview);
    connect(ui->btn_clearTable_cmdCtrl, &QPushButton::clicked, this, &MainWindow::clearTableview);
    connect(ui->btn_clearTable_biaoding, &QPushButton::clicked, this, &MainWindow::clearTableview);

    setupAutoScroll(ui->tableView, &m_autoScrollMain);
    setupAutoScroll(ui->tableView_cmdCtrl, &m_autoScrollCmdCtrl);
    setupAutoScroll(ui->tableView_biaoding, &m_autoScrollBiaoding);
    updatePauseButtonText(ui->btn_pause, m_autoScrollMain);
    updatePauseButtonText(ui->btn_pause_cmdCtrl, m_autoScrollCmdCtrl);
    updatePauseButtonText(ui->btn_pause_biaoding, m_autoScrollBiaoding);

    // 解析数据显示联动
    connect(ui->checkBox_parseData, &QCheckBox::toggled,
            this, &MainWindow::onParseCheckBoxToggled);
    connect(ui->checkBox_parseData_cmdCtrl, &QCheckBox::toggled,
            this, &MainWindow::onParseCheckBoxToggled);
    connect(ui->checkBox_parseData_biaoding, &QCheckBox::toggled,
            this, &MainWindow::onParseCheckBoxToggled);

    // 初始化状态：默认按主界面 checkbox 为准
    onParseCheckBoxToggled(ui->checkBox_parseData->isChecked());
    //
    setupHexInput(ui->lineEdit_frameID_cmdCtrl, 8);
    dataFilter_cmdCtrl = setupHexInput(ui->lineEdit_data_cmdCtrl, 8);
    setupHexInput(ui->lineEdit_frameID_biaoding, 8);
    dataFilter_biaoding = setupHexInput(ui->lineEdit_data_biaoding, 8);

    cmdCtrlTimer = new QTimer(this);
    connect(cmdCtrlTimer, &QTimer::timeout, this, &MainWindow::sendCmdCtrlData2Dev);
    biaodingTimer = new QTimer(this);
    connect(biaodingTimer, &QTimer::timeout, this, &MainWindow::sendBiaodingData2Dev);

    connect(ui->btn_comDoc_biaoding, &QPushButton::clicked,
            this, &MainWindow::onComDocClicked);

    connect(ui->btn_comDoc_cmdCtrl, &QPushButton::clicked,
            this, &MainWindow::onComDocClicked);

    connect(ui->btn_comDoc, &QPushButton::clicked,
            this, &MainWindow::onComDocClicked);
}

void MainWindow::initErrorTableview()
{
    ui->tableView_error->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableView_error->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableView_error->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableView_error->setAlternatingRowColors(true);
    ui->tableView_error->verticalHeader()->setVisible(false);

    ui->tableView_error->setWordWrap(false);
    ui->tableView_error->setTextElideMode(Qt::ElideRight);
    ui->tableView_error->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->tableView_error->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    ui->tableView_error->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    m_errorModel = new ErrorTableModel(this);
    ui->tableView_error->setModel(m_errorModel);

    QHeaderView *header = ui->tableView_error->horizontalHeader();

    // 初始宽度由代码设置，用户可以手动拖动
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setStretchLastSection(false);

    ui->tableView_error->setColumnWidth(0, 36);   // 序号
    ui->tableView_error->setColumnWidth(1, 80);   // 信号名称
    ui->tableView_error->setColumnWidth(2, 160);  // 信号描述
    ui->tableView_error->setColumnWidth(3, 70);   // 是否故障
    ui->tableView_error->setColumnWidth(4, 70);   // 信号值
    ui->tableView_error->setColumnWidth(5, 1671);  // 信号值描述

    m_errorModel->setMaxRows(1000);
    m_errorModel->setFilterMode(ErrorTableModel::ShowFaultOnly);

    QRegularExpression regExp("^[1-9]\\d{0,3}$");
    ui->lineEdit->setValidator(new QRegularExpressionValidator(regExp, this));
}

void MainWindow::initBiaodingPage()
{
    ui->spinBox_curAngle->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->doubleSpinBox->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->spinBox_motorSpeed->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->doubleSpinBox_curSpeed->setAttribute(Qt::WA_TransparentForMouseEvents);
}

bool MainWindow::toggleCanDevice()
{
    if (!mconnect)
    {
        int devType = ui->comboBox_devType->currentIndex() + 3;
        int devIndex = ui->comboBox_devIndex->currentIndex();
        int canIndex = ui->comboBox_canIndex->currentIndex();

        QString str = ui->comboBox_baud->currentText();
        str.remove(QRegularExpression("[^0-9]"));
        int baud = str.toUInt();

        int mode = ui->comboBox_mode->currentIndex();

        emit sigOpenCanDevice(devType, devIndex, baud, canIndex, mode);

        // 不要在这里 mconnect = true
        // 不要在这里 emit sigStartReceive()
        // 等 CANWorker::deviceOpened(true) 后再处理

        return true;
    }
    else
    {
        emit sigStopHeart();
        emit sigStopReceive();
        emit sigCloseCanDevice();

        mconnect = false;

        ui->btn_heart->setText("开启线控");
        ui->btn_heart_cmdCtrl->setText("开启线控");
        ui->btn_heart_biaoding->setText("开启线控");

        updateConnectButtons();
        return true;
    }
}

void MainWindow::updateConnectButtons()
{
    QString text = mconnect ? "关闭can设备" : "启动can设备";

    ui->btn_connectDev->setText(text);
    ui->btn_connectDev_cmdCtrl->setText(text);
    ui->btn_connectDev_biaoding->setText(text);
}

void MainWindow::updateGearButtons()
{
    auto updateOneGroup = [this](const QVector<QPushButton*>& group)
    {
        for (int i = 0; i < group.size(); ++i)
        {
            QSignalBlocker blocker(group[i]);
            group[i]->setChecked(i == m_currentIndex);
        }
    };

    updateOneGroup(m_group_main);
    updateOneGroup(m_group_cmd);
    updateOneGroup(m_group_biaoding);
}

void MainWindow::setGroupState(const QVector<QPushButton *> &group, GearState state)
{
    for (int i = 0; i < group.size(); ++i) {
        group[i]->setChecked(i == static_cast<int>(state));
    }
}

void MainWindow::onMainGroupStateChanged(GearState state)
{
    switch (state)
    {
    case GearState::P:
        qDebug() << "Main group selected: P";
        // TODO: 点击 P 后的操作
        vehCtrlCmd.gearCtrl = 3;
        break;
    case GearState::R:
        qDebug() << "Main group selected: R";
        // TODO: 点击 R 后的操作
        vehCtrlCmd.gearCtrl = 2;
        break;
    case GearState::N:
        qDebug() << "Main group selected: N";
        // TODO: 点击 N 后的操作
        vehCtrlCmd.gearCtrl = 0;
        break;
    case GearState::D:
        qDebug() << "Main group selected: D";
        // TODO: 点击 D 后的操作
        vehCtrlCmd.gearCtrl = 1;
        break;
    default:
        break;
    }
    emit sigUpdateVehCtrlCmd(vehCtrlCmd);
}

void MainWindow::initModeCheckBox()
{
    ui->checkBox_auto_biaoding->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->checkBox_yaokong_biaoding->setAttribute(Qt::WA_TransparentForMouseEvents);

    ui->checkBox_auto_cmdCtrl->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->checkBox_yaokong_cmdCtrl->setAttribute(Qt::WA_TransparentForMouseEvents);

    QButtonGroup *modeGroup = new QButtonGroup(this);
    modeGroup->addButton(ui->checkBox_auto, 0);
    modeGroup->addButton(ui->checkBox_yaokong, 1);
    modeGroup->setExclusive(true);
    // 监听“新选中”的按钮
    connect(modeGroup, &QButtonGroup::idToggled,
            this, [this](int id, bool checked)
            {
                if (!checked)
                    return;   // 只处理“新选中”

                switch (id)
                {
                case 0:
                    qDebug() << "选中了 auto";
                    vehCtrlCmd.gearCtrl = 0x03;
                    break;
                case 1:
                    qDebug() << "选中了 yaokong";
                    vehCtrlCmd.gearCtrl = 0x01;
                    break;
                default:
                    break;
                }
            });
    ui->checkBox_auto->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->checkBox_yaokong->setAttribute(Qt::WA_TransparentForMouseEvents);
}

void MainWindow::initSteeringWheels()
{
    m_steeringWheels = {
        ui->wgt_steeringWheel,
        ui->wgt_steeringWheel_cmdCtrl,
        ui->wgt_steeringWheel_biaoding
    };
    ui->wgt_steeringWheel->setSliderEnabled(true);
    ui->wgt_steeringWheel_cmdCtrl->setSliderEnabled(false);
    ui->wgt_steeringWheel_biaoding->setSliderEnabled(false);

    // 主控变化 -> 其他两个同步
    connect(ui->wgt_steeringWheel, &SteeringWheelWithSlider::angleChanged,
            this, [this](double a)
            {
                strCtrlCmd.strAngTar = steerConvert(a);
                emit sigSendStrCtrlOnce(strCtrlCmd);
                if (a < 0) {
                    // 左转
                    lightCtrlCmd.turnLightCtrl = 1;
                    emit sigSendLightCtrlOnce(lightCtrlCmd);
                } else if (a > 0) {
                    lightCtrlCmd.turnLightCtrl = 2;
                    emit sigSendLightCtrlOnce(lightCtrlCmd);
                } else {
                    lightCtrlCmd.turnLightCtrl = 0;
                    emit sigSendLightCtrlOnce(lightCtrlCmd);
                }
            });
}

void MainWindow::setSteeringAngle(double angle)
{
    ui->wgt_steeringWheel_cmdCtrl->setAngle(angle);
    ui->wgt_steeringWheel_biaoding->setAngle(angle);
}

void MainWindow::initGaugeGroups()
{
    m_gauges = {
        ui->wgt_zdxc,
        ui->wgt_zdxc_cmdCtrl,
        ui->wgt_zdxc_biaoding
    };

    ui->wgt_zdxc->setSliderInteractive(true);
    ui->wgt_zdxc_cmdCtrl->setSliderInteractive(false);
    ui->wgt_zdxc_biaoding->setSliderInteractive(false);

    connect(ui->wgt_zdxc, &GaugeWithSlider::valueChanged,
            this, [this](double v)
            {
        brkCtrlCmd.brkPreTar = v;
        emit sigSendBrkCtrlOnce(brkCtrlCmd);
            });
}

void MainWindow::setGaugeValue(double value)
{
    ui->wgt_zdxc_cmdCtrl->setValue(value);
    ui->wgt_zdxc_biaoding->setValue(value);
}

void MainWindow::initSpeedGaugeGroups()
{
    m_speedGauges = {
        ui->wgt_speed,
        ui->wgt_speed_cmdCtrl,
        ui->wgt_speed_biaoding
    };

    ui->wgt_speed->setSliderInteractive(true);
    ui->wgt_speed_cmdCtrl->setSliderInteractive(false);
    ui->wgt_speed_biaoding->setSliderInteractive(false);

    connect(ui->wgt_speed, &GaugeWithSlider::valueChanged,
            this, [this](double v)
            {
        accCtrlCmd.motoSpdTar = v;
        emit sigSendAccCtrlOnce(accCtrlCmd);
            });
}

void MainWindow::initBattery()
{
    ui->wgt_V->setMaxVoltage(69);
    ui->wgt_V_cmdCtrl->setMaxVoltage(69);
    ui->wgt_V_biaoding->setMaxVoltage(69);
}



void MainWindow::setSpeedGaugeValue(double value)
{
    ui->wgt_speed_cmdCtrl->setValue(value);
    ui->wgt_speed_biaoding->setValue(value);
}

void MainWindow::setMainTurnLightState(TurnLightState state)
{
    m_mainTurnLightState = state;

    ui->wgt_turnLeft->setOn(state == TurnLightState::Left);
    ui->wgt_turnRight->setOn(state == TurnLightState::Right);
    ui->wgt_hazardLight->setOn(state == TurnLightState::Hazard);
}

void MainWindow::setMainBeamLightState(BeamLightState state)
{
    m_mainBeamLightState = state;

    ui->wgt_lowBeam->setOn(state == BeamLightState::LowBeam);
    ui->wgt_highBeam->setOn(state == BeamLightState::HighBeam);
}

void MainWindow::setCmdTurnLightState(TurnLightState state)
{
    ui->wgt_turnLeft_cmdCtrl->setOn(state == TurnLightState::Left);
    ui->wgt_turnRight_cmdCtrl->setOn(state == TurnLightState::Right);
    ui->wgt_hazardLight_cmdCtrl->setOn(state == TurnLightState::Hazard);
}

void MainWindow::setCmdBeamLightState(BeamLightState state)
{
    ui->wgt_lowBeam_cmdCtrl->setOn(state == BeamLightState::LowBeam);
    ui->wgt_highBeam_cmdCtrl->setOn(state == BeamLightState::HighBeam);
}

void MainWindow::setCmdBrakeLight(bool on)
{
    ui->wgt_brakeLight->setOn(on);
}

void MainWindow::setBattery(double voltage, double battery)
{
    ui->wgt_V->setVoltage(voltage);
    ui->wgt_V_cmdCtrl->setVoltage(voltage);
    ui->wgt_V_biaoding->setVoltage(voltage);

    ui->wgt_battery->setValue(battery);
    ui->wgt_battery_cmdCtrl->setValue(battery);
    ui->wgt_battery_biaoding->setValue(battery);
}

void MainWindow::checkResizeDirection(const QPoint &cursorPos)
{
    int x = cursorPos.x();
    int y = cursorPos.y();
    int w = width();
    int h = height();
    int margin = 4; // 边界范围

    resizeDirection = Qt::Edges();

    if (x < margin) resizeDirection |= Qt::LeftEdge;
    if (x > w - margin) resizeDirection |= Qt::RightEdge;
    if (y < margin) resizeDirection |= Qt::TopEdge;
    if (y > h - margin) resizeDirection |= Qt::BottomEdge;
}

void MainWindow::updateCursorShape(const QPoint &cursorPos)
{
    if (isMaximized()) {
        setCursor(Qt::ArrowCursor);  // 🔹 窗口最大化时强制鼠标箭头
        return;
    }

    checkResizeDirection(cursorPos);

    if (resizeDirection == (Qt::LeftEdge | Qt::TopEdge) || resizeDirection == (Qt::RightEdge | Qt::BottomEdge)) {
        setCursor(Qt::SizeFDiagCursor);
    } else if (resizeDirection == (Qt::RightEdge | Qt::TopEdge) || resizeDirection == (Qt::LeftEdge | Qt::BottomEdge)) {
        setCursor(Qt::SizeBDiagCursor);
    } else if (resizeDirection & (Qt::LeftEdge | Qt::RightEdge)) {
        setCursor(Qt::SizeHorCursor);
    } else if (resizeDirection & (Qt::TopEdge | Qt::BottomEdge)) {
        setCursor(Qt::SizeVerCursor);
    } else {
        setCursor(Qt::ArrowCursor);
    }
}

void MainWindow::resizeWindow(const QPoint &delta)
{
    QRect newGeom = geometry();

    if (resizeDirection & Qt::LeftEdge) {
        newGeom.setLeft(qMin(newGeom.right() - 100, newGeom.left() + delta.x())); // 最小宽度100
    }
    if (resizeDirection & Qt::RightEdge) {
        newGeom.setRight(qMax(newGeom.left() + 100, newGeom.right() + delta.x()));
    }
    if (resizeDirection & Qt::TopEdge) {
        newGeom.setTop(qMin(newGeom.bottom() - 100, newGeom.top() + delta.y())); // 最小高度100
    }
    if (resizeDirection & Qt::BottomEdge) {
        newGeom.setBottom(qMax(newGeom.top() + 100, newGeom.bottom() + delta.y()));
    }

    setGeometry(newGeom);
}

void MainWindow::enableMouseTrackingForAll(QWidget *parent)
{
    if (!parent) return;

    parent->setMouseTracking(true);

    // 遍历所有子控件
    foreach (QObject *obj, parent->children()) {
        QWidget *widget = qobject_cast<QWidget *>(obj);
        if (widget) {
            enableMouseTrackingForAll(widget);  // 递归调用
        }
    }
}

HexInputFilter *MainWindow::setupHexInput(QLineEdit *lineEdit, int maxBytes)
{
    HexInputFilter* filter = new HexInputFilter(maxBytes, lineEdit);
    lineEdit->installEventFilter(filter);
    return filter;
}

bool MainWindow::isDataLengthValid(QLineEdit *lineEdit, QComboBox *comboBox)
{
    QString text = lineEdit->text().simplified().toUpper();
    text.replace(" ", ""); // 删除空格

    // 16进制字符串检查（最多 16 个字符，即 8 字节）
    QRegularExpression hexRegex("^[0-9A-Fa-f]{1,16}$");
    if (!hexRegex.match(text).hasMatch()) {
        qDebug() << "输入格式错误";
        return false;
    }

    // 转换为 QByteArray 并计算字节数
    int dataLength = QByteArray::fromHex(text.toUtf8()).size();

    // 获取 QComboBox 选中的值
    int selectedLength = comboBox->currentText().toInt();
    return dataLength == selectedLength;
}

void MainWindow::setupAutoScroll(QTableView *view, bool *autoScrollFlag)
{
    if (!view || !view->verticalScrollBar())
        return;

    QScrollBar *bar = view->verticalScrollBar();

    // 用户手动滚动时：如果离开底部，就停止自动跟随；回到底部，就恢复自动跟随
    connect(bar, &QScrollBar::valueChanged, this,
            [bar, autoScrollFlag](int value)
            {
                *autoScrollFlag = (value == bar->maximum());
            });

    // model 新增数据时：如果当前表格允许自动跟随，就滚到底部
    connect(m_frameModel, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex &, int, int)
            {
                QTableView *view = currentFrameView();
                if (!view)
                    return;

                if (view == ui->tableView && m_autoScrollMain)
                    view->scrollToBottom();
                else if (view == ui->tableView_cmdCtrl && m_autoScrollCmdCtrl)
                    view->scrollToBottom();
                else if (view == ui->tableView_biaoding && m_autoScrollBiaoding)
                    view->scrollToBottom();
            });
}

void MainWindow::updatePauseButtonText(QPushButton *button, bool autoScrollEnabled)
{
    if (!button)
        return;

    button->setText(autoScrollEnabled ? QStringLiteral("暂停刷新")
                                      : QStringLiteral("继续刷新"));
}

void MainWindow::scrollViewToBottom(QTableView *view)
{
    if (view)
        view->scrollToBottom();
}

QTableView* MainWindow::currentFrameView() const
{
    QWidget *page = ui->stackedWidget->currentWidget();

    if (page == ui->page_GUICtrl)
        return ui->tableView;
    if (page == ui->page_cmdCtrl)
        return ui->tableView_cmdCtrl;
    if (page == ui->page_biaoding)
        return ui->tableView_biaoding;

    return nullptr;
}

void MainWindow::bindFrameModelToCurrentView()
{
    ui->tableView->setModel(nullptr);
    ui->tableView_cmdCtrl->setModel(nullptr);
    ui->tableView_biaoding->setModel(nullptr);

    if (QTableView *view = currentFrameView())
    {
        view->setModel(m_frameModel);
        setCanTableColumnWidth(view);   // 重点：setModel 后再设置列宽
    }
}

void MainWindow::setCanTableColumnWidth(QTableView *view)
{
    if (!view)
        return;

    QHeaderView *header = view->horizontalHeader();

    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setStretchLastSection(false);

    view->setColumnWidth(0, 50);    // 序号
    view->setColumnWidth(1, 56);    // 传输方向
    view->setColumnWidth(2, 44);    // 帧ID
    view->setColumnWidth(3, 44);    // 帧类型
    view->setColumnWidth(4, 44);    // 帧格式
    view->setColumnWidth(5, 149);   // 原始数据
    view->setColumnWidth(6, 538);   // 数据解析
}

void MainWindow::setWorkMode(ControlMode mode)
{
    bool isAuto = (mode == ControlMode::Auto);

    setExclusivePair(ui->checkBox_auto_biaoding,
                     ui->checkBox_yaokong_biaoding,
                     isAuto);

    setExclusivePair(ui->checkBox_auto_cmdCtrl,
                     ui->checkBox_yaokong_cmdCtrl,
                     isAuto);
}

void MainWindow::setExclusivePair(QCheckBox *autoBox, QCheckBox *yaokongBox, bool isAuto)
{
    autoBox->setChecked(isAuto);
    yaokongBox->setChecked(!isAuto);
}

void MainWindow::setGear(GearState state)
{
    m_slaveState = state;
    setGroupState(m_group_cmd, state);
    setGroupState(m_group_biaoding, state);
}

void MainWindow::onControlButtonClicked()
{
    QObject *obj = sender();
    if (!obj)
        return;

    if (obj == ui->btn_GUICtrl)
    {
        ui->stackedWidget->setCurrentWidget(ui->page_GUICtrl);
    }
    else if (obj == ui->btn_cmdCtrl)
    {
        ui->stackedWidget->setCurrentWidget(ui->page_cmdCtrl);
    }
    else if (obj == ui->btn_biaoding)
    {
        ui->stackedWidget->setCurrentWidget(ui->page_biaoding);
    }
}

void MainWindow::onAnyConnectButtonClicked()
{
    toggleCanDevice();
}

void MainWindow::UpdateVehStat(VehStat stat)
{
    // 工作模式 挡位 故障 电压 电量
    switch (stat.vehModeStat) {
    case 1:
        setWorkMode(ControlMode::YaoKong);
        break;
    case 3:
        setWorkMode(ControlMode::Auto);
            break;
    default:
        break;
    }

    switch (stat.gearStat) {
    case 0:
        setGear(N);
            break;
    case 1:
        setGear(D);
            break;
    case 2:
        setGear(R);
            break;
    case 3:
        setGear(P);
            break;
    default:
        break;
    }

    setBattery(stat.battUdc, stat.battSOC);

    ErrorRow row;
    row.signalName = "VehFault";
    row.signalDesc = "整车故障状态";
    if (stat.vehFault == 0) {
        row.isFault = false;
    } else {
        row.isFault = true;
    }
    row.signalValue = QString::number(stat.vehFault);
    row.valueDesc = "0=无故障;1=CAN通讯故障;2=EPS转向故障;3=MCU驱动故障;4=EHB制动故障;5=急停状态（遥控急停或车身急停按键被按下）;6=BMS电池故障;7=EPS通讯故障（CAN线掉线）;8=EHB通讯故障（CAN线掉线）;9=遥控器数值故障（遥控器设置被更改）;10=遥控器CAN通讯故障（CAN线掉线）;11=遥控器未打开";
    m_errorModel->appendRow(row);

}

void MainWindow::UpdateStrStat(StrStat stat)
{
    // 转角 故障
    qint16 str = static_cast<qint16>(stat.strAngAct);

    setSteeringAngle(str*(-2.7));
    ui->spinBox_curAngle->setValue(stat.strAngAct);
    ErrorRow row;
    row.signalName = "StrFault";
    row.signalDesc = "转向故障信息";
    if (stat.strFault == 0) {
        row.isFault = false;
    } else {
        row.isFault = true;
    }
    row.signalValue = QString::number(stat.strFault);
    row.valueDesc = "0=无故障;1=故障";
    m_errorModel->appendRow(row);
}

void MainWindow::UpdateAccStat(AccStat stat)
{
    // 车速 电机转速 故障
    setSpeedGaugeValue(stat.motoSpdAct);

    // 电机转速
    ui->spinBox_motorSpeed->setValue(stat.motoSpdAct);
    // 车速
    ui->doubleSpinBox_curSpeed->setValue(stat.vehSpdAct*0.01*3.6);

    ErrorRow row;
    row.signalName = "AccFault";
    row.signalDesc = "驱动故障信息";
    if (stat.accFault == 0) {
        row.isFault = false;
    } else {
        row.isFault = true;
    }
    row.signalValue = QString::number(stat.accFault);
    row.valueDesc = "0=无故障;1=故障";
    m_errorModel->appendRow(row);
}

void MainWindow::UpdateBrkStat(BrkStat stat)
{
    // 最大压力值设定值反馈 实际制动压力 故障
    setGaugeValue(stat.brkPreAct);

    if (stat.brkLightStat == 0) {
        setCmdBrakeLight(false);
    } else {
        setCmdBrakeLight(true);
    }

    ErrorRow row;
    row.signalName = "BrkFault";
    row.signalDesc = "制动故障信息";
    if (stat.brkFault == 0) {
        row.isFault = false;
    } else {
        row.isFault = true;
    }
    row.signalValue = QString::number(stat.brkFault);
    row.valueDesc = "0=无故障;1=故障";
    m_errorModel->appendRow(row);
}

void MainWindow::UpdateLightStat(LightStat stat)
{
    switch (stat.turnLightStat) {
    case 0:
        setCmdTurnLightState(TurnLightState::Off);
        break;
    case 1:
        setCmdTurnLightState(TurnLightState::Left);
        break;
    case 2:
        setCmdTurnLightState(TurnLightState::Right);
        break;
    case 3:
        setCmdTurnLightState(TurnLightState::Hazard);
        break;
    default:
        setCmdTurnLightState(TurnLightState::Off);
        break;
    }

    switch (stat.beamLightStat) {
    case 0:
        setCmdBeamLightState(BeamLightState::Off);
        break;
    case 1:
        setCmdBeamLightState(BeamLightState::LowBeam);
        break;
    case 2:
        setCmdBeamLightState(BeamLightState::HighBeam);
        break;
    default:

        break;
    }

}

void MainWindow::onFrameItemReady(CanFrameItem item)
{
    m_frameModel->appendFrame(item);
}

void MainWindow::toggleHeart()
{

    if (!mconnect) {
        QMessageBox::warning(this, "提示", "设备未连接!");
        return;
    }

    if (sending)
    {
        emit sigStopHeart();
        sending = false;

        ui->btn_heart->setText("开启线控");
        ui->btn_heart_cmdCtrl->setText("开启线控");
        ui->btn_heart_biaoding->setText("开启线控");
    }
    else
    {
        emit sigUpdateVehCtrlCmd(vehCtrlCmd);
        emit sigStartHeart();
        sending = true;

        ui->btn_heart->setText("关闭线控");
        ui->btn_heart_cmdCtrl->setText("关闭线控");
        ui->btn_heart_biaoding->setText("关闭线控");
    }
}

void MainWindow::clearTableview()
{
    m_frameModel->clear();
}

void MainWindow::exportDataView()
{
    QString filePath = QFileDialog::getSaveFileName(
        this,
        "保存数据",
        "data.csv",
        "CSV Files (*.csv)");

    if (filePath.isEmpty())
        return;

    if (!m_frameModel->saveToCsv(filePath))
    {
        QMessageBox::warning(this, "错误", "保存失败！");
    }
    else
    {
        QMessageBox::information(this, "提示", "保存成功！");
    }
}

void MainWindow::sendCmdCtrlData2Dev()
{
    cmdCtrlCurrentTimes++;
    if (cmdCtrlCurrentTimes > cmdCtrlSendTimes){
        cmdCtrlTimer->stop();
        cmdCtrlCurrentTimes = 0;
        return;
    }
    // 发送信号
    emit sendCanFrame(cmdCtrlSendData);
}

void MainWindow::sendBiaodingData2Dev()
{
    biaodingCurrentTimes++;
    if (biaodingCurrentTimes > biaodingSendTimes){
        biaodingTimer->stop();
        biaodingCurrentTimes = 0;
        return;
    }
    // 发送信号
    emit sendCanFrame(biaodingSendData);
}

void MainWindow::on_checkBox_checkStateChanged(const Qt::CheckState &arg1)
{
    if (arg1 == Qt::Checked) {
        // 勾选时执行
        m_errorModel->setFilterMode(ErrorTableModel::ShowFaultOnly);
    } else if (arg1 == Qt::Unchecked) {
        // 未勾选时执行
        qDebug() << "未勾选";
        m_errorModel->setFilterMode(ErrorTableModel::ShowAll);
    }
}


void MainWindow::on_pushButton_clicked()
{
    m_errorModel->setMaxRows(ui->lineEdit->text().toUInt());
}

void MainWindow::on_btn_clearErrorView_clicked()
{
    m_errorModel->clear();
}


void MainWindow::on_btn_exportErrorView_clicked()
{
    QString filePath = QFileDialog::getSaveFileName(
        this,
        "导出故障列表",
        "error.csv",
        "CSV Files (*.csv)");

    if (filePath.isEmpty())
        return;

    if (!m_errorModel->exportToCsv(filePath))
    {
        QMessageBox::warning(this, "错误", "导出失败！");
    }
    else
    {
        QMessageBox::information(this, "提示", "导出成功！");
    }
}


void MainWindow::on_btn_setBrkPreMax_clicked()
{
    if (!mconnect) {
        QMessageBox::warning(this, "提示", "设备未连接!");
        return;
    }
    if (!sending) {
        QMessageBox::warning(this, "提示", "请先开启线控模式！");
        return;
    }
    brkCtrlCmd.brkPreTar = ui->spinBox_brkPreMax->value();
    brkCtrlCmd.brkPreMax = ui->spinBox_brkPreMax->value();
    emit sigSendBrkCtrlOnce(brkCtrlCmd);
    // QMessageBox::information(this, "提示", "最大压力执行成功");
    QTimer::singleShot(1000, this, [this]() {

        brkCtrlCmd.brkPreTar = 0;
        emit sigSendBrkCtrlOnce(brkCtrlCmd);
        QMessageBox::information(this,
                                 "提示",
                                 "最大压力执行成功！");
    });
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        QWidget *clickedWidget = childAt(event->pos());

        // 仅当鼠标点击 wgt_top 时，才允许拖动窗口
        bool canDrag = (clickedWidget == ui->wgt_top);

        if (clickedWidget && clickedWidget->inherits("QToolButton")) {
            return;  // 点击的是按钮，不执行拖动或缩放
        }

        mousePressed = true;
        lastMousePos = event->globalPosition().toPoint();
        isDragging = false;
        isResizing = false;
        resizeDirection = Qt::Edges();

        if (isMaximized()) {
            if (canDrag) {
                isDragging = true;  // 仅允许拖动，不调整大小
                normalGeometry = geometry();
            }
        } else {
            checkResizeDirection(event->pos());
            if (resizeDirection != Qt::Edges()) {
                isResizing = true;  // 进入调整大小模式
            } else if (canDrag) {
                isDragging = true;  // 进入拖动模式
            }
        }
    }
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (!mousePressed) {
        if (!isMaximized()) {  // 🔹 窗口最大化时不更新鼠标光标
            updateCursorShape(event->pos());
        } else {
            setCursor(Qt::ArrowCursor);
        }
        return;
    }
    QPoint delta = event->globalPosition().toPoint() - lastMousePos;

    if (isMaximized() && isDragging) {
        // 退出最大化，并调整窗口位置
        showNormal();
        maxButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarMaxButton));
        move(event->globalPosition().toPoint() - QPoint(width() / 2, 10));
    } else if (isResizing && !isMaximized()) {  // 🔹 窗口最大化时不能调整大小
        resizeWindow(delta);
    } else if (isDragging) {  // 只有在 isDragging 允许时才拖动窗口
        move(pos() + delta);
    }

    lastMousePos = event->globalPosition().toPoint();
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
    Q_UNUSED(event);
    mousePressed = false;
    isDragging = false;
    isResizing = false;
    resizeDirection = Qt::Edges();
}



void MainWindow::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        QWidget *clickedWidget = childAt(event->pos());

        // 仅当鼠标点击 wgt_top 时，才允许拖动窗口
        if (clickedWidget == ui->wgt_top) {
            if (isMaximized()) {
                showNormal();
                maxButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarMaxButton));
            } else {
                showMaximized();
                maxButton->setIcon(style()->standardIcon(QStyle::SP_TitleBarNormalButton));
            }

        }
    }
}


void MainWindow::on_comboBox_dataLen_cmdCtrl_currentIndexChanged(int index)
{
    dataFilter_cmdCtrl->setMaxBytes(index+1);
    ui->lineEdit_data_cmdCtrl->update();
}


void MainWindow::on_comboBox_dataLen_biaoding_currentIndexChanged(int index)
{
    dataFilter_biaoding->setMaxBytes(index+1);
    ui->lineEdit_data_biaoding->update();
}


void MainWindow::on_pushButton_send_biaoding_clicked()
{
    if (!mconnect) {
        QMessageBox::warning(this, "提示", "设备未连接!");
        return;
    }
    if (!sending) {
        QMessageBox::warning(this, "提示", "请先开启线控模式！");
        return;
    }
    if (ui->lineEdit_data_biaoding->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入数据！");
        return;
    }
    if (ui->lineEdit_frameID_biaoding->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入帧ID！");
        return;
    }
    if (ui->lineEdit_sendTimes_biaoding->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入发送次数！");
        return;
    }
    if (ui->lineEdit_sendTimes_biaoding->text() != "1" && ui->lineEdit_sendCycle_biaoding->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入发送周期！");
        return;
    }
    if (!isDataLengthValid(ui->lineEdit_data_biaoding, ui->comboBox_dataLen_biaoding)) {
        QMessageBox::warning(this, "警告", "数据长度与设置长度不一致！");
        return;
    }
    biaodingSendTimes = ui->lineEdit_sendTimes_biaoding->text().toUInt();
    QString str = ui->lineEdit_frameID_biaoding->text().simplified().toUpper();
    str.replace(" ", ""); // 删除空格
    bool ok;
    biaodingSendData.ID = str.toUInt(&ok, 16);
    biaodingSendData.SendType = ui->comboBox_sendType_biaoding->currentIndex();
    biaodingSendData.RemoteFlag = ui->comboBox_frameType_biaoding->currentIndex();
    biaodingSendData.ExternFlag = ui->comboBox_frameFormat_biaoding->currentIndex();
    biaodingSendData.DataLen = ui->comboBox_dataLen_biaoding->currentIndex()+1;

    QString text = ui->lineEdit_data_biaoding->text().simplified().toUpper(); // 去除空格并转换为大写
    text.replace(" ", ""); // 删除空格
    QByteArray byteArray = QByteArray::fromHex(text.toUtf8()); // 转换为 QByteArray
    int length = qMin(byteArray.size(), 8); // 限制最大 8 字节
    memcpy(biaodingSendData.Data, byteArray.constData(), length);
    biaodingTimer->start(ui->lineEdit_sendCycle_biaoding->text().toUInt());
}


void MainWindow::on_pushButton_send_cmdCtrl_clicked()
{
    if (!mconnect) {
        QMessageBox::warning(this, "提示", "设备未连接!");
        return;
    }
    if (!sending) {
        QMessageBox::warning(this, "提示", "请先开启线控模式！");
        return;
    }
    if (ui->lineEdit_data_cmdCtrl->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入数据！");
        return;
    }
    if (ui->lineEdit_frameID_cmdCtrl->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入帧ID！");
        return;
    }
    if (ui->lineEdit_sendTimes_cmdCtrl->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入发送次数！");
        return;
    }
    if (ui->lineEdit_sendTimes_cmdCtrl->text() != "1" && ui->lineEdit_sendCycle_cmdCtrl->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入发送周期！");
        return;
    }
    if (!isDataLengthValid(ui->lineEdit_data_cmdCtrl, ui->comboBox_dataLen_cmdCtrl)) {
        QMessageBox::warning(this, "警告", "数据长度与设置长度不一致！");
        return;
    }
    cmdCtrlSendTimes = ui->lineEdit_sendTimes_cmdCtrl->text().toUInt();
    QString str = ui->lineEdit_frameID_cmdCtrl->text().simplified().toUpper();
    str.replace(" ", ""); // 删除空格
    bool ok;
    cmdCtrlSendData.ID = str.toUInt(&ok, 16);
    cmdCtrlSendData.SendType = ui->comboBox_sendType_cmdCtrl->currentIndex();
    cmdCtrlSendData.RemoteFlag = ui->comboBox_frameType_cmdCtrl->currentIndex();
    cmdCtrlSendData.ExternFlag = ui->comboBox_frameFormat_cmdCtrl->currentIndex();
    cmdCtrlSendData.DataLen = ui->comboBox_dataLen_cmdCtrl->currentIndex()+1;

    QString text = ui->lineEdit_data_cmdCtrl->text().simplified().toUpper(); // 去除空格并转换为大写
    text.replace(" ", ""); // 删除空格
    QByteArray byteArray = QByteArray::fromHex(text.toUtf8()); // 转换为 QByteArray
    int length = qMin(byteArray.size(), 8); // 限制最大 8 字节
    memcpy(cmdCtrlSendData.Data, byteArray.constData(), length);
    cmdCtrlTimer->start(ui->lineEdit_sendCycle_cmdCtrl->text().toUInt());
}


void MainWindow::on_btn_pause_clicked()
{
    m_autoScrollMain = !m_autoScrollMain;

    if (m_autoScrollMain)
        scrollViewToBottom(ui->tableView);

    updatePauseButtonText(ui->btn_pause, m_autoScrollMain);
}


void MainWindow::on_btn_pause_cmdCtrl_clicked()
{
    m_autoScrollCmdCtrl = !m_autoScrollCmdCtrl;

    if (m_autoScrollCmdCtrl)
        scrollViewToBottom(ui->tableView_cmdCtrl);

    updatePauseButtonText(ui->btn_pause_cmdCtrl, m_autoScrollCmdCtrl);
}


void MainWindow::on_btn_pause_biaoding_clicked()
{
    m_autoScrollBiaoding = !m_autoScrollBiaoding;

    if (m_autoScrollBiaoding)
        scrollViewToBottom(ui->tableView_biaoding);

    updatePauseButtonText(ui->btn_pause_biaoding, m_autoScrollBiaoding);
}

void MainWindow::onParseCheckBoxToggled(bool checked)
{
    QSignalBlocker blocker1(ui->checkBox_parseData);
    QSignalBlocker blocker2(ui->checkBox_parseData_cmdCtrl);
    QSignalBlocker blocker3(ui->checkBox_parseData_biaoding);

    ui->checkBox_parseData->setChecked(checked);
    ui->checkBox_parseData_cmdCtrl->setChecked(checked);
    ui->checkBox_parseData_biaoding->setChecked(checked);

    if (m_frameModel)
        m_frameModel->setParseEnabled(checked);
}


void MainWindow::on_btn_xcbiaoding_clicked()
{
    if (!mconnect) {
        QMessageBox::warning(this, "提示", "设备未连接!");
        return;
    }
    if (!sending) {
        QMessageBox::warning(this, "提示", "请先开启线控模式！");
        return;
    }
    // 第一步：立即执行
    strCtrlCmd.strAngTar = ui->spinBox_leftNumber->value();
    emit sigSendStrCtrlOnce(strCtrlCmd);

    // 第二步：3秒后
    QTimer::singleShot(3000, this, [this]() {
        strCtrlCmd.strAngTar = ui->spinBox_rightNumber->value();
        emit sigSendStrCtrlOnce(strCtrlCmd);
    });

    // 第三步：再过3秒（总共6秒）
    QTimer::singleShot(6000, this, [this]() {
        strCtrlCmd.strAngTar = 0;
        emit sigSendStrCtrlOnce(strCtrlCmd);
    });

    QTimer::singleShot(7000, this, [this]() {

        QMessageBox::information(this,
                                 "提示",
                                 "行程标定完成！");
    });
}


void MainWindow::on_btn_lwbiaoding_clicked()
{
    if (!mconnect) {
        QMessageBox::warning(this, "提示", "设备未连接!");
        return;
    }
    if (!sending) {
        QMessageBox::warning(this, "提示", "请先开启线控模式！");
        return;
    }
    strCtrlCmd.strAngTar = 0;
    emit sigSendStrCtrlOnce(strCtrlCmd);
    QTimer::singleShot(1000, this, [this]() {

        QMessageBox::information(this,
                                 "提示",
                                 "零位标定完成！");
    });
}


void MainWindow::on_btn_setMaxSpeed_clicked()
{
    if (!mconnect) {
        QMessageBox::warning(this, "提示", "设备未连接!");
        return;
    }
    if (!sending) {
        QMessageBox::warning(this, "提示", "请先开启线控模式！");
        return;
    }
    accCtrlCmd.motoSpdTar = ui->doubleSpinBox_setSpeed->value();
    emit sigSendAccCtrlOnce(accCtrlCmd);
    QTimer::singleShot(5000, this, [this]() {

        accCtrlCmd.motoSpdTar = 0;
        emit sigSendAccCtrlOnce(accCtrlCmd);
        QMessageBox::information(this,
                                 "提示",
                                 "最大转速执行成功！");
    });
}

void MainWindow::onComDocClicked()
{
    QString filePath = QCoreApplication::applicationDirPath()
    + "/config/线控协议.xlsx";

    if (!QFile::exists(filePath)) {
        qDebug() << "文件不存在:" << filePath;
        return;
    }

    QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
}


void MainWindow::on_btn_motorBiaoding_clicked()
{
    QString exePath = QCoreApplication::applicationDirPath()
    + "/CanDebugTools/CanDebugTools.exe";

    if (!QFile::exists(exePath)) {
        QMessageBox::warning(this, "提示", "CAN调试工具不存在！");
        return;
    }

    bool ok = QProcess::startDetached(exePath);

    if (!ok) {
        QMessageBox::warning(this, "提示", "启动失败！");
    }
}

