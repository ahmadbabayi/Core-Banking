#ifndef HTTPSERVER_H
#define HTTPSERVER_H

#include <QTcpServer>

class HttpRouter;

namespace HttpBoundary
{
class IActorContextResolver;
}

class HttpServer : public QTcpServer
{
public:
    // actorContextResolver is the opt-in development identity mode for
    // POST /api/v1/deposits. A null resolver keeps the mode OFF and preserves
    // the legacy deposit path. Only pass a resolver for direct local
    // development; never for proxied or shared traffic.
    explicit HttpServer(
        HttpRouter& router,
        HttpBoundary::IActorContextResolver* actorContextResolver = nullptr,
        QObject* parent = nullptr
    );

protected:
    void incomingConnection(
        qintptr socketDescriptor
    ) override;

private:
    HttpRouter& router;
    HttpBoundary::IActorContextResolver* actorContextResolver = nullptr;
};

#endif // HTTPSERVER_H
