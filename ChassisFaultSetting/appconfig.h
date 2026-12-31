#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QHash>

class AppConfig : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString appTitle READ appTitle NOTIFY loaded)
    Q_PROPERTY(QVariantList navModel READ navModel NOTIFY loaded)
    Q_PROPERTY(QString resetFrame READ resetFrame NOTIFY loaded)

public:
    explicit AppConfig(QObject *parent = nullptr);

    bool load(const QString &filePath);

    QString appTitle() const;
    QVariantList navModel() const;
    QString resetFrame() const;

    Q_INVOKABLE QString pageTitle(const QString &pageId) const;
    Q_INVOKABLE QVariantList sections(const QString &pageId) const;
    Q_INVOKABLE QVariantList allFaults() const;

signals:
    void loaded();

private:
    QString m_appTitle;
    QString m_resetFrame;
    QVariantList m_navModel;
    QHash<QString, QString> m_pageTitles;
    QHash<QString, QVariantList> m_pageSections;
    QVariantList m_allFaults;
};
