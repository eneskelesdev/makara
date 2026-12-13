// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Minimal raw HTTP/1.1 server on QTcpServer for QA tests of the network layer (T-013). Unlike FakeTmdbServer it lets a
// test script every byte of the answer (any status, any Retry-After value, empty or non-JSON bodies, redirects), or
// misbehave (never answer, close the connection without an answer), and records every request with all of its
// headers and the raw request target (so the exact on-the-wire encoding can be checked). Header-only, Qt Network only.

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>

#include <functional>
#include <utility>

class ScriptedHttpServer : public QObject
{
public:
    struct Request
    {
        QByteArray method;
        QByteArray target; // raw request target as sent, e.g. "/tmdb/3/search/movie?query=a%2Bb"
        QList<std::pair<QByteArray, QByteArray>> headers;
        qint64 receivedMs = 0;

        [[nodiscard]] QByteArray header(const QByteArray &name) const
        {
            for (const auto &[key, value] : headers) {
                if (key.compare(name, Qt::CaseInsensitive) == 0) {
                    return value;
                }
            }
            return {};
        }
        [[nodiscard]] QByteArray path() const
        {
            const qsizetype mark = target.indexOf('?');
            return mark < 0 ? target : target.left(mark);
        }
        [[nodiscard]] QByteArray rawQuery() const
        {
            const qsizetype mark = target.indexOf('?');
            return mark < 0 ? QByteArray() : target.mid(mark + 1);
        }
        // Query item decoded the way an HTML form / typical server does it ('+' is a space, then percent-decoding).
        [[nodiscard]] QString formValue(const QByteArray &name) const
        {
            for (const QByteArray &pair : rawQuery().split('&')) {
                const qsizetype eq = pair.indexOf('=');
                const QByteArray key = eq < 0 ? pair : pair.left(eq);
                if (key == name) {
                    QByteArray value = eq < 0 ? QByteArray() : pair.mid(eq + 1);
                    value.replace('+', ' ');
                    return QString::fromUtf8(QByteArray::fromPercentEncoding(value));
                }
            }
            return {};
        }
    };

    struct Response
    {
        enum class Action { Respond, Hang, Close };
        Action action = Action::Respond;
        int status = 200;
        QList<std::pair<QByteArray, QByteArray>> headers;
        QByteArray body;
        // Content-Length to announce instead of body.size() (a larger value plus Close-after-write simulates a body
        // cut off after the status line, T-015).
        qint64 contentLength = -1;
        bool closeAfterWrite = false; // abort the connection right after writing (no graceful end)
    };

    using Handler = std::function<Response(const Request &, int index)>;

    explicit ScriptedHttpServer(QObject *parent = nullptr)
        : QObject(parent)
    {
        m_clock.start();
        QObject::connect(&m_server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *socket = m_server.nextPendingConnection()) {
                socket->setParent(this);
                m_sockets.append(socket);
                QObject::connect(socket, &QTcpSocket::readyRead, this, [this, socket] { onReadyRead(socket); });
            }
        });
    }

    bool listen() { return m_server.listen(QHostAddress::LocalHost, 0); }
    [[nodiscard]] quint16 port() const { return m_server.serverPort(); }
    [[nodiscard]] QByteArray base() const { return "http://127.0.0.1:" + QByteArray::number(port()); }

    void setHandler(Handler handler) { m_handler = std::move(handler); }
    [[nodiscard]] const QList<Request> &requests() const { return m_requests; }
    [[nodiscard]] qsizetype requestCount() const { return m_requests.size(); }
    [[nodiscard]] qint64 elapsedMs() const { return m_clock.elapsed(); }

    static Response json(int status, QByteArray body, QList<std::pair<QByteArray, QByteArray>> headers = {})
    {
        headers.append(std::pair<QByteArray, QByteArray>("Content-Type", "application/json;charset=utf-8"));
        return Response{.action = Response::Action::Respond, .status = status, .headers = headers, .body = body};
    }

private:
    void onReadyRead(QTcpSocket *socket)
    {
        QByteArray &buffer = m_buffers[socket];
        buffer += socket->readAll();
        for (;;) {
            const qsizetype end = buffer.indexOf("\r\n\r\n");
            if (end < 0) {
                return;
            }
            const QByteArray head = buffer.left(end);
            buffer.remove(0, end + 4); // GET requests: no body
            const QList<QByteArray> lines = head.split('\n');
            Request request;
            const QList<QByteArray> requestLine = lines.value(0).trimmed().split(' ');
            request.method = requestLine.value(0);
            request.target = requestLine.value(1);
            for (qsizetype i = 1; i < lines.size(); ++i) {
                const QByteArray line = lines[i].trimmed();
                const qsizetype colon = line.indexOf(':');
                if (colon > 0) {
                    request.headers.append({line.left(colon).trimmed(), line.mid(colon + 1).trimmed()});
                }
            }
            request.receivedMs = m_clock.elapsed();
            const int index = static_cast<int>(m_requests.size());
            m_requests.append(request);
            const Response response = m_handler ? m_handler(request, index) : json(200, "{}");
            if (response.action == Response::Action::Hang) {
                return; // never answers (the client's timeout must fire)
            }
            if (response.action == Response::Action::Close) {
                socket->abort();
                return;
            }
            QByteArray out = "HTTP/1.1 " + QByteArray::number(response.status) + " Scripted\r\n";
            for (const auto &[name, value] : response.headers) {
                out += name + ": " + value + "\r\n";
            }
            const qint64 length = response.contentLength >= 0 ? response.contentLength : response.body.size();
            out += "Content-Length: " + QByteArray::number(length) + "\r\nConnection: close\r\n\r\n";
            out += response.body;
            socket->write(out);
            if (response.closeAfterWrite) {
                socket->flush();
                socket->abort();
                return;
            }
            socket->disconnectFromHost();
            return;
        }
    }

    QTcpServer m_server;
    QList<QPointer<QTcpSocket>> m_sockets;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QList<Request> m_requests;
    Handler m_handler;
    QElapsedTimer m_clock;
};
