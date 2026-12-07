#ifndef HEARTRATEHTTPSERVER_H
#define HEARTRATEHTTPSERVER_H

// ============================================================================
//  heartratehttpserver.h  ——  OBS / 浏览器叠加用的最小 HTTP + SSE 服务
//
//  · 只监听 127.0.0.1，不出网
//  · GET /      返回一个透明背景的心率小页（大数字 + 阶段 + 波形）
//  · GET /sse   服务器推送（Server-Sent Events），每个心率都推一条
//  · 默认关闭，主界面勾选后启动；端口从 18700 起自动避让
//
//  用途：在 OBS 里加「浏览器」源，地址填 http://127.0.0.1:18700，
//        勾选「关闭源时关闭」并把 CSS 设为允许透明，即可录进直播画面。
// ============================================================================

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QList>
#include <QtGlobal>

class QTcpServer;
class QTcpSocket;

class HeartRateHttpServer : public QObject
{
    Q_OBJECT
public:
    explicit HeartRateHttpServer(QObject *parent = nullptr);
    ~HeartRateHttpServer() override;

    bool start(quint16 preferPort = 18700);
    void stop();
    bool isRunning() const;
    quint16 port() const { return m_port; }

public slots:
    // 与 OverlayWindow::bpmUpdated(int, QString, QString) 签名一致，可直接 connect
    void publish(int bpm, const QString &zoneName, const QString &colorHex);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onSocketDisconnected();

private:
    QTcpServer        *m_server = nullptr;
    QList<QTcpSocket *> m_sseClients;
    QByteArray          m_lastEvent;
    quint16             m_port = 0;
};

#endif // HEARTRATEHTTPSERVER_H