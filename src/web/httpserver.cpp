#include "httpserver.h"

#include "httprouter.h"
#include "apiresponse.h"
#include "actorcontextresolver.h"
#include "depositidentitygate.h"

#include "../application/contracts/actorcontext.h"

#include <QTcpSocket>
#include <QDebug>

#include <optional>

namespace
{

QByteArray createHttpResponse(
    const QByteArray& status,
    const QByteArray& body
)
{
    QByteArray response;

    response +=
        "HTTP/1.1 " + status + "\r\n";

    response +=
        "Content-Type: application/json\r\n";

    response +=
        "Content-Length: "
        + QByteArray::number(body.size())
        + "\r\n";

    response +=
        "Connection: close\r\n";

    response +=
        "\r\n";

    response += body;

    return response;
}

void sendHttpResponse(
    QTcpSocket* socket,
    const QByteArray& status,
    const QByteArray& body
)
{
    const QByteArray response =
        createHttpResponse(
            status,
            body
        );

    qDebug()
        << "HTTP response status:"
        << status;

    socket->write(response);
    socket->flush();

    qDebug()
        << "HTTP response bytes written:"
        << response.size();

    if (socket->bytesToWrite() == 0)
    {
        socket->disconnectFromHost();
        return;
    }

    QObject::connect(
        socket,
        &QTcpSocket::bytesWritten,
        socket,
        [socket]()
        {
            if (socket->bytesToWrite() == 0)
            {
                socket->disconnectFromHost();
            }
        },
        Qt::UniqueConnection
    );
}

}

HttpServer::HttpServer(
    HttpRouter& router,
    HttpBoundary::IActorContextResolver* actorContextResolver,
    QObject* parent
)
    : QTcpServer(parent),
      router(router),
      actorContextResolver(actorContextResolver)
{
}

void HttpServer::incomingConnection(
    qintptr socketDescriptor
)
{
    QTcpSocket* socket =
        new QTcpSocket(this);

    if (!socket->setSocketDescriptor(
            socketDescriptor))
    {
        qDebug()
            << "Failed to set socket descriptor:"
            << socket->errorString();

        socket->deleteLater();
        return;
    }

    qDebug()
        << "Client connected:"
        << socket->peerAddress().toString()
        << socket->peerPort();

    auto* requestBuffer =
        new QByteArray();

    connect(
        socket,
        &QTcpSocket::readyRead,
        this,
        [socket, requestBuffer, this]()
        {
            requestBuffer->append(
                socket->readAll()
            );

            qDebug()
                << "Received bytes:"
                << requestBuffer->size();

            const int headerEnd =
                requestBuffer->indexOf(
                    "\r\n\r\n"
                );

            if (headerEnd == -1)
            {
                return;
            }

            const int bodyStart =
                headerEnd + 4;

            const QByteArray header =
                requestBuffer->left(
                    headerEnd
                );

            int contentLength = 0;
            bool hasAuthorizationHeader = false;

            const QList<QByteArray> headerLines =
                header.split('\n');

            for (const QByteArray& rawLine :
                 headerLines)
            {
                const QByteArray line =
                    rawLine.trimmed();

                const QByteArray lowerLine =
                    line.toLower();

                if (lowerLine.startsWith(
                        "content-length:"))
                {
                    const QByteArray value =
                        line.mid(
                            QByteArray(
                                "Content-Length:"
                            ).size()
                        ).trimmed();

                    contentLength =
                        value.toInt();
                }
                else if (lowerLine.startsWith(
                             "authorization:"))
                {
                    // Presence only. The value is never read, logged, or
                    // forwarded; it is used solely to know that
                    // authentication was attempted, which disables the
                    // development test actor.
                    hasAuthorizationHeader = true;
                }
            }

            const int receivedBodySize =
                requestBuffer->size()
                - bodyStart;

            if (receivedBodySize <
                contentLength)
            {
                qDebug()
                    << "Waiting for complete body."
                    << "Expected:"
                    << contentLength
                    << "Received:"
                    << receivedBodySize;

                return;
            }

            const int firstLineEnd =
                requestBuffer->indexOf(
                    "\r\n"
                );

            if (firstLineEnd == -1)
            {
                sendHttpResponse(
                    socket,
                    "400 Bad Request",
                    ApiResponse::error(
                        "BAD_HTTP_REQUEST",
                        "Bad Request"
                    )
                );

                return;
            }

            const QByteArray requestLine =
                requestBuffer->left(
                    firstLineEnd
                ).trimmed();

            const QList<QByteArray> parts =
                requestLine.split(' ');

            if (parts.size() < 3)
            {
                sendHttpResponse(
                    socket,
                    "400 Bad Request",
                    ApiResponse::error(
                        "BAD_HTTP_REQUEST",
                        "Bad Request"
                    )
                );

                return;
            }

            const QByteArray method =
                parts.at(0);

            const QByteArray target =
                parts.at(1);

            /*
             * Separate URL path from query string.
             *
             * Example:
             *
             * /api/v1/customers?nationalId=0012345683
             *
             * becomes:
             *
             * path  = /api/v1/customers
             * query = nationalId=0012345683
             */
            const int querySeparator =
                target.indexOf('?');

            QByteArray path;
            QByteArray query;

            if (querySeparator == -1)
            {
                path = target;
            }
            else
            {
                path =
                    target.left(
                        querySeparator
                    );

                query =
                    target.mid(
                        querySeparator + 1
                    );
            }

            /*
             * Extract request body.
             */
            const QByteArray body =
                requestBuffer->mid(
                    bodyStart,
                    contentLength
                );

            /*
             * Opt-in development identity mode for POST /api/v1/deposits
             * only. The mode is OFF when no resolver is configured: the
             * legacy path is preserved and the deposit carries no actor.
             *
             * When a resolver is configured, the accepted socket peer and
             * Authorization-header presence are the only facts supplied. An
             * unresolved identity is rejected here, before the router (and
             * therefore before any UnitOfWork) is reached. The peer address
             * comes from the accepted socket, never from a forwarded header.
             * A local proxy can still appear as loopback, so this mode is for
             * direct local development only and must not be enabled for
             * proxied traffic.
             */
            std::optional<AccessControl::ActorContext> actor;

            if (actorContextResolver != nullptr &&
                method == "POST" &&
                path == "/api/v1/deposits")
            {
                HttpBoundary::RequestIdentityFacts facts;
                facts.peerAddress = socket->peerAddress();
                // Presence is represented explicitly; the value itself is
                // never retained.
                facts.authorizationHeader =
                    hasAuthorizationHeader
                        ? std::optional<QByteArray>(QByteArray())
                        : std::nullopt;

                const HttpBoundary::DepositIdentityDecision decision =
                    HttpBoundary::resolveDepositIdentity(
                        actorContextResolver, facts);

                if (decision.rejected)
                {
                    sendHttpResponse(
                        socket,
                        decision.response.status,
                        decision.response.body
                    );

                    return;
                }

                actor = decision.actor;
            }

            /*
             * Delegate routing to HttpRouter.
             */
            const HttpResponse response =
                router.route(
                    method,
                    path,
                    query,
                    body,
                    actor
                );

            sendHttpResponse(
                socket,
                response.status,
                response.body
            );
        }
    );

    connect(
        socket,
        &QTcpSocket::disconnected,
        socket,
        [socket, requestBuffer]()
        {
            delete requestBuffer;
            socket->deleteLater();
        }
    );
}
