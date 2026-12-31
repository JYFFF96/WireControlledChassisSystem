#include "appconfig.h"

#include <QFile>
#include <QDomDocument>
#include <QDebug>

AppConfig::AppConfig(QObject *parent)
    : QObject(parent)
{
}

bool AppConfig::load(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "打开配置文件失败:" << filePath;
        return false;
    }

    QDomDocument doc;
    QString errorMsg;
    int errorLine = 0;
    int errorColumn = 0;

    if (!doc.setContent(&file, &errorMsg, &errorLine, &errorColumn)) {
        qWarning() << "解析XML失败:" << errorMsg
                   << "line:" << errorLine
                   << "column:" << errorColumn;
        return false;
    }

    QDomElement root = doc.documentElement();
    if (root.tagName() != "AppConfig") {
        qWarning() << "XML根节点不是 AppConfig";
        return false;
    }

    m_appTitle.clear();
    m_resetFrame.clear();
    m_navModel.clear();
    m_pageTitles.clear();
    m_pageSections.clear();
    m_allFaults.clear();

    m_appTitle = root.firstChildElement("AppTitle").text().trimmed();

    QDomElement commandsElement = root.firstChildElement("Commands");
    m_resetFrame = commandsElement.firstChildElement("ResetFrame").text().trimmed();
    if (m_resetFrame.isEmpty()) {
        m_resetFrame = QStringLiteral("#R:1,2,3,4,5,6,7,8;RS:0,0,0,0,0,0,0,0;C:1,2,3,4,5;CS:0,0,0,0,0;%");
    }

    QDomElement navElement = root.firstChildElement("Navigation");
    QDomNodeList navItems = navElement.elementsByTagName("Item");

    for (int i = 0; i < navItems.count(); ++i) {
        QDomElement itemElement = navItems.at(i).toElement();

        QVariantMap item;
        item["id"] = itemElement.attribute("id");
        item["name"] = itemElement.attribute("name");
        item["pageType"] = itemElement.attribute("pageType");

        m_navModel.append(item);
    }

    QDomElement pagesElement = root.firstChildElement("FaultPages");
    QDomNodeList pageNodes = pagesElement.elementsByTagName("Page");

    for (int i = 0; i < pageNodes.count(); ++i) {
        QDomElement pageElement = pageNodes.at(i).toElement();

        QString pageId = pageElement.attribute("id");
        QString pageTitle = pageElement.attribute("title");

        m_pageTitles.insert(pageId, pageTitle);

        QVariantList sections;

        QDomNodeList sectionNodes = pageElement.elementsByTagName("Section");
        for (int j = 0; j < sectionNodes.count(); ++j) {
            QDomElement sectionElement = sectionNodes.at(j).toElement();

            QVariantMap section;
            section["title"] = sectionElement.attribute("title");

            QVariantList faults;

            QDomNodeList faultNodes = sectionElement.elementsByTagName("Fault");
            for (int k = 0; k < faultNodes.count(); ++k) {
                QDomElement faultElement = faultNodes.at(k).toElement();

                QVariantMap fault;
                fault["text"] = faultElement.attribute("text");
                fault["key"] = faultElement.attribute("key");
                fault["cmd"] = faultElement.attribute("cmd");

                // 继电器组包和联动控制需要的元数据，直接从 XML 透传给 QML。
                // boardId: 报文 ID；relayIndex: 报文 R；groupId: 同一组两根线；
                // line: 线号 1/2；faultType: short/open/loose。
                fault["boardId"] = faultElement.attribute("boardId");
                fault["relayIndex"] = faultElement.attribute("relayIndex");
                fault["groupId"] = faultElement.attribute("groupId");
                fault["line"] = faultElement.attribute("line");
                fault["faultType"] = faultElement.attribute("faultType");
                fault["pageId"] = pageId;
                fault["pageTitle"] = pageTitle;

                QString clickable = faultElement.attribute("clickable", "true").trimmed().toLower();
                fault["clickable"] = !(clickable == "false" || clickable == "0" || clickable == "no");

                faults.append(fault);
                m_allFaults.append(fault);
            }

            section["items"] = faults;
            sections.append(section);
        }

        m_pageSections.insert(pageId, sections);
    }

    emit loaded();
    return true;
}

QString AppConfig::appTitle() const
{
    return m_appTitle;
}

QVariantList AppConfig::navModel() const
{
    return m_navModel;
}

QString AppConfig::resetFrame() const
{
    return m_resetFrame;
}

QString AppConfig::pageTitle(const QString &pageId) const
{
    return m_pageTitles.value(pageId);
}

QVariantList AppConfig::sections(const QString &pageId) const
{
    return m_pageSections.value(pageId);
}

QVariantList AppConfig::allFaults() const
{
    return m_allFaults;
}
