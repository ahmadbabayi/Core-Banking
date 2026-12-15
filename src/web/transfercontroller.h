#ifndef TRANSFERCONTROLLER_H
#define TRANSFERCONTROLLER_H

#include "../application/transferservice.h"
#include "httpresponse.h"

#include "../application/contracts/actorcontext.h"

#include <QByteArray>
#include <optional>

class TransferController
{
public:
    explicit TransferController(TransferService& service);

    HttpResponse transfer(
        const QByteArray& body,
        const std::optional<AccessControl::ActorContext>& attribution = std::nullopt);

private:
    TransferService& service;
};

#endif // TRANSFERCONTROLLER_H
