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
    // actorContextResolver is the opt-in development attribution mode for the
    // financial transaction creation routes (deposit, withdrawal, transfer and
    // reversal). A null resolver keeps the mode OFF and preserves the legacy
    // paths. Only pass a resolver for direct local development; never for
    // proxied or shared traffic. The resolved actor is recorded as attribution
    // only; it does not authenticate or authorize the request.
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
