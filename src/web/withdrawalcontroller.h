#ifndef WITHDRAWALCONTROLLER_H
#define WITHDRAWALCONTROLLER_H

#include "../application/withdrawalservice.h"
#include "httpresponse.h"

#include "../application/contracts/actorcontext.h"

#include <QByteArray>
#include <optional>

class WithdrawalController
{
public:
    explicit WithdrawalController(WithdrawalService& service);

    HttpResponse withdraw(
        const QByteArray& body,
        const std::optional<AccessControl::ActorContext>& attribution = std::nullopt);

private:
    WithdrawalService& service;
};

#endif // WITHDRAWALCONTROLLER_H
