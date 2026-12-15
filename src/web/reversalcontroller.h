#ifndef REVERSALCONTROLLER_H
#define REVERSALCONTROLLER_H

#include "../application/reversalservice.h"
#include "httpresponse.h"

#include "../application/contracts/actorcontext.h"

#include <QByteArray>
#include <QtGlobal>
#include <optional>

class ReversalController
{
public:
    explicit ReversalController(ReversalService& service);

    HttpResponse reverse(
        qint64 transactionId,
        const QByteArray& body,
        const std::optional<AccessControl::ActorContext>& attribution = std::nullopt);

private:
    ReversalService& service;
};

#endif // REVERSALCONTROLLER_H