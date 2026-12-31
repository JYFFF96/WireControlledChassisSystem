#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QCoreApplication>
#include <QDebug>

#include "appconfig.h"
#include "backend.h"
#include "serialmanager.h"
#include "wifimanager.h"
#include "transporthub.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    QCoreApplication::setOrganizationName("zxkedu");
    QCoreApplication::setApplicationName("ChassisFaultConfirmation");

    AppConfig appConfig;
    const QString configPath = QCoreApplication::applicationDirPath() + "/config/AppConfig.xml";
    if (!appConfig.load(configPath)) {
        qWarning() << "配置文件加载失败:" << configPath;
    }

    Backend backend;
    SerialManager serial;
    WifiManager wifi;
    TransportHub hub(&backend, &serial, &wifi);

    backend.setHub(&hub);
    backend.setFaultDefinitions(appConfig.allFaults());

    QObject::connect(&serial, &SerialManager::frameDecoded, &hub, &TransportHub::applyIncoming);
    QObject::connect(&wifi, &WifiManager::frameDecoded, &hub, &TransportHub::applyIncoming);
    QObject::connect(&wifi, &WifiManager::frameDecodedWithIp, &hub, &TransportHub::applyIncomingWithIp);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("AppConfig", &appConfig);
    engine.rootContext()->setContextProperty("Backend", &backend);
    engine.rootContext()->setContextProperty("Serial", &serial);
    engine.rootContext()->setContextProperty("Wifi", &wifi);
    engine.rootContext()->setContextProperty("Hub", &hub);

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.loadFromModule("ChassisFaultConfirmation", "Main");
    return app.exec();
}
