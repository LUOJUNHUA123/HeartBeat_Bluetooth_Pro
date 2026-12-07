#include "heartratehttpserver.h"

#include <QTcpServer>
#include <QTcpSocket>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>

// ---------------------------------------------------------------------------
//  叠加页面：透明背景，大数字 + 阶段中文 + 波形，一个 EventSource 吃全部数据
// ---------------------------------------------------------------------------
static const char kPageHtml[] = R"PAGE(<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8">
<title>心率叠加</title>
<style>
  html,body{margin:0;height:100%;background:transparent;overflow:hidden}
  body{display:flex;align-items:center;justify-content:center;
       font-family:"Microsoft YaHei UI","Segoe UI",sans-serif;color:#E8EEF7}
  #card{display:flex;align-items:center;gap:14px;padding:10px 18px;border-radius:16px;
        background:rgba(11,14,19,.55);border:1px solid rgba(51,214,192,.25);
        backdrop-filter:blur(2px)}
  #wave{display:block}
  #side{display:flex;flex-direction:column;gap:4px;min-width:86px}
  #bpm{font-size:64px;font-weight:800;line-height:1;
       font-variant-numeric:tabular-nums;color:#E8EEF7}
  #unit{font-size:12px;letter-spacing:3px;color:#8A97AB}
  #zone{font-size:16px;font-weight:700;letter-spacing:2px;color:#8A97AB}
  #stat{display:flex;align-items:center;gap:6px;font-size:12px;color:#8A97AB}
  #dot{width:8px;height:8px;border-radius:4px;background:#3DDC84;
       box-shadow:0 0 8px #3DDC84;transition:background .3s}
</style></head>
<body>
<div id="card">
  <canvas id="wave"></canvas>
  <div id="side">
    <div id="bpm">--</div>
    <div id="unit">BPM</div>
    <div id="zone">等待数据</div>
    <div id="stat"><span id="dot"></span><span id="cn">未连接</span></div>
  </div>
</div>
<script>
(function(){
  var CAP = 120, pts = [];
  var bpmEl  = document.getElementById('bpm');
  var zoneEl = document.getElementById('zone');
  var cnEl   = document.getElementById('cn');
  var dotEl  = document.getElementById('dot');
  var canvas = document.getElementById('wave');
  var W = 150, H = 64;
  var dpr = window.devicePixelRatio || 1;
  canvas.width = W * dpr; canvas.height = H * dpr;
  canvas.style.width = W + 'px'; canvas.style.height = H + 'px';
  var ctx = canvas.getContext('2d');
  ctx.scale(dpr, dpr);
  var color = '#3DDC84';

  function rgba(hex, a){
    var n = parseInt(hex.slice(1), 16);
    return 'rgba(' + ((n>>16)&255) + ',' + ((n>>8)&255) + ',' + (n&255) + ',' + a + ')';
  }

  function draw(){
    ctx.clearRect(0, 0, W, H);
    if (pts.length < 2) return;
    var yMin = 45, yMax = 185, last = CAP - 1;
    var off = CAP - pts.length;
    function X(i){ return (i + off) * (W / last); }
    function Y(v){
      v = Math.min(yMax, Math.max(yMin, v));
      return H - (v - yMin) / (yMax - yMin) * H;
    }
    var i;
    // 渐变填充
    var g = ctx.createLinearGradient(0, H, 0, 0);
    g.addColorStop(0, rgba(color, 0.00));
    g.addColorStop(1, rgba(color, 0.35));
    ctx.beginPath();
    ctx.moveTo(X(0), Y(pts[0]));
    for (i = 1; i < pts.length; i++) ctx.lineTo(X(i), Y(pts[i]));
    ctx.lineTo(X(pts.length - 1), H);
    ctx.lineTo(X(0), H);
    ctx.closePath();
    ctx.fillStyle = g; ctx.fill();
    // 折线
    ctx.beginPath();
    ctx.moveTo(X(0), Y(pts[0]));
    for (i = 1; i < pts.length; i++) ctx.lineTo(X(i), Y(pts[i]));
    ctx.strokeStyle = color; ctx.lineWidth = 2;
    ctx.lineJoin = 'round'; ctx.lineCap = 'round'; ctx.stroke();
    // 最新点
    var lx = X(pts.length - 1), ly = Y(pts[pts.length - 1]);
    ctx.beginPath(); ctx.arc(lx, ly, 2.6, 0, Math.PI * 2);
    ctx.fillStyle = color; ctx.fill();
  }

  var es = new EventSource('/sse');
  es.onmessage = function(e){
    var d;
    try { d = JSON.parse(e.data); } catch (_) { return; }
    if (d.color) {
      color = d.color;
      dotEl.style.background = color;
      dotEl.style.boxShadow = '0 0 8px ' + color;
      zoneEl.style.color = color;
      bpmEl.style.color = (d.zone === '高压' || d.zone === '爆表') ? color : '#E8EEF7';
    }
    var bpm = Number(d.bpm) || 0;
    bpmEl.textContent = bpm > 0 ? bpm : '--';
    zoneEl.textContent = d.zone || '--';
    cnEl.textContent = bpm > 0 ? '实时' : '未佩戴';
    pts.push(Math.max(0, bpm));
    if (pts.length > CAP) pts.shift();
    draw();
  };
  es.onerror = function(){ cnEl.textContent = '连接中断，正在重试…'; };
})();
</script>
</body></html>
)PAGE";

HeartRateHttpServer::HeartRateHttpServer(QObject *parent)
    : QObject(parent)
{
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection,
            this, &HeartRateHttpServer::onNewConnection);
}

HeartRateHttpServer::~HeartRateHttpServer()
{
    stop();
}

bool HeartRateHttpServer::isRunning() const
{
    return m_server && m_server->isListening();
}

bool HeartRateHttpServer::start(quint16 preferPort)
{
    if (isRunning())
        return true;

    for (quint16 p = preferPort; p < quint16(preferPort + 10); ++p) {
        if (m_server->listen(QHostAddress::LocalHost, p)) {
            m_port = p;
            qInfo() << "[heart-http] listening on http://127.0.0.1:" << p;
            return true;
        }
    }
    qWarning() << "[heart-http] no free port around" << preferPort;
    return false;
}

void HeartRateHttpServer::stop()
{
    for (QTcpSocket *s : m_sseClients) {
        if (!s) continue;
        s->disconnectFromHost();
        s->deleteLater();
    }
    m_sseClients.clear();
    m_lastEvent.clear();
    if (m_server && m_server->isListening())
        m_server->close();
    m_port = 0;
}

void HeartRateHttpServer::publish(int bpm, const QString &zoneName, const QString &colorHex)
{
    QJsonObject o;
    o.insert(QStringLiteral("bpm"),  bpm);
    o.insert(QStringLiteral("zone"), zoneName);
    o.insert(QStringLiteral("color"), colorHex);

    QByteArray line = QByteArrayLiteral("data: ")
                    + QJsonDocument(o).toJson(QJsonDocument::Compact)
                    + QByteArrayLiteral("\n\n");
    m_lastEvent = line;

    if (m_sseClients.isEmpty())
        return;

    for (int i = m_sseClients.size() - 1; i >= 0; --i) {
        QTcpSocket *s = m_sseClients.at(i);
        if (!s) {
            m_sseClients.removeAt(i);
            continue;
        }
        if (s->state() != QAbstractSocket::ConnectedState) {
            m_sseClients.removeAt(i);
            s->deleteLater();
            continue;
        }
        if (s->write(line) < 0) {
            m_sseClients.removeAt(i);
            s->deleteLater();
            continue;
        }
        s->flush();
    }
}

void HeartRateHttpServer::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QTcpSocket *s = m_server->nextPendingConnection();
        connect(s, &QTcpSocket::readyRead,
                this, &HeartRateHttpServer::onReadyRead);
        connect(s, &QTcpSocket::disconnected,
                this, &HeartRateHttpServer::onSocketDisconnected);
    }
}

void HeartRateHttpServer::onReadyRead()
{
    QTcpSocket *s = qobject_cast<QTcpSocket *>(sender());
    if (!s)
        return;

    // SSE 客户端连接后不再发请求，直接丢弃杂项
    if (m_sseClients.contains(s)) {
        s->readAll();
        return;
    }

    const QByteArray req   = s->readAll();
    const QByteArray first = req.left(req.indexOf("\r\n"));
    const QList<QByteArray> parts = first.split(' ');
    const QByteArray path = (parts.size() >= 2) ? parts.at(1) : QByteArrayLiteral("/");

    if (path.startsWith("/sse")) {
        s->write(QByteArrayLiteral(
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/event-stream; charset=utf-8\r\n"
            "Cache-Control: no-cache\r\n"
            "Connection: keep-alive\r\n"
            "Access-Control-Allow-Origin: *\r\n\r\n"));
        m_sseClients.append(s);
        if (!m_lastEvent.isEmpty())
            s->write(m_lastEvent);
        s->flush();
        return;
    }

    const QByteArray body = QByteArray(kPageHtml);
    QByteArray head = QByteArrayLiteral(
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/html; charset=utf-8\r\n"
        "Cache-Control: no-store\r\n");
    head += QByteArrayLiteral("Content-Length: ");
    head += QByteArray::number(qlonglong(body.size()));
    head += QByteArrayLiteral("\r\nConnection: close\r\n\r\n");

    s->write(head);
    s->write(body);
    s->flush();
    s->disconnectFromHost();
}

void HeartRateHttpServer::onSocketDisconnected()
{
    QTcpSocket *s = qobject_cast<QTcpSocket *>(sender());
    if (!s)
        return;
    m_sseClients.removeAll(s);
    s->deleteLater();
}