#ifndef DEPOSITCONTROLLER_H
#define DEPOSITCONTROLLER_H

#include "../application/depositservice.h"
#include "httpresponse.h"

#include "../application/contracts/actorcontext.h"

#include <QByteArray>
#include <optional>

class DepositController
{
public:
    explicit DepositController(DepositService& service);

    HttpResponse deposit(
        const QByteArray& body,
        const std::optional<AccessControl::ActorContext>& actor,
        const std::optional<AccessControl::ActorContext>& attribution = std::nullopt);

private:
    DepositService& service;
};

#endif // DEPOSITCONTROLLER_H
