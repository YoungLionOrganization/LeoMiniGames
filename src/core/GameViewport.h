// SPDX-License-Identifier: LicenseRef-LMG-SAPEL-1.0
#pragma once
#include <QObject>
#include <QVariantMap>
#include <QPointer>
class QQuickWindow;

class GameViewport final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal safeWidth READ safeWidth NOTIFY changed)
    Q_PROPERTY(qreal safeHeight READ safeHeight NOTIFY changed)
    Q_PROPERTY(qreal safeTop READ safeTop NOTIFY changed)
    Q_PROPERTY(qreal safeBottom READ safeBottom NOTIFY changed)
    Q_PROPERTY(qreal safeLeft READ safeLeft NOTIFY changed)
    Q_PROPERTY(qreal safeRight READ safeRight NOTIFY changed)
    Q_PROPERTY(qreal density READ density NOTIFY changed)
    Q_PROPERTY(bool portrait READ portrait NOTIFY changed)
    Q_PROPERTY(bool landscape READ landscape NOTIFY changed)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
public:
    explicit GameViewport(QObject *parent = nullptr);
    qreal safeWidth() const; qreal safeHeight() const; qreal safeTop() const; qreal safeBottom() const; qreal density() const;
    qreal safeLeft() const { return m_left; }
    qreal safeRight() const { return m_right; }
    bool portrait() const; bool landscape() const; bool valid() const;
    Q_INVOKABLE QVariantMap windowInsets(QObject *item);
    Q_INVOKABLE void update(qreal width, qreal height, qreal top = 0.0, qreal bottom = 0.0, qreal density = 1.0, qreal left = 0.0, qreal right = 0.0);
signals:
    void changed();
    void nativeInsetsChanged();
private:
    QPointer<QQuickWindow> m_window;
    qreal m_left = 0.0, m_right = 0.0;
    qreal m_width = 1.0, m_height = 1.0, m_top = 0.0, m_bottom = 0.0, m_density = 1.0;
};
