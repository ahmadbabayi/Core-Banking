#ifndef COREBANKING_AUDITEVENT_H
#define COREBANKING_AUDITEVENT_H

#include "iauthorizationdecider.h"

#include <QUuid>
#include <optional>
#include <variant>

namespace AccessControl {

// Read access means a result was prepared for release, not network delivery.
using ReadAccessPrepared = std::variant<ReadAccountStatement, ReadTransaction,
                                        ReadFullJournal, ReadLedgerActivity, ReadTrialBalance>;

struct FinancialChange
{
    std::variant<Deposit, Withdraw, Transfer, ReverseTransaction> operation;
    qint64 transactionId;
    std::optional<qint64> journalId;
};

struct TextChange { QString before; QString after; };

struct ProvinceChange
{
    UpdateProvince operation;
    std::optional<TextChange> code;
    std::optional<TextChange> name;
};

struct LedgerAccountStatusChange
{
    ChangeLedgerAccountStatus operation;
    TextChange status;
};

// Success-path event only. Identifiers and UTC time come from the application,
// not from the request. No request/response bodies, credentials, or raw keys.
struct AuditEvent
{
    QUuid eventId;
    QDateTime recordedAtUtc;
    ActorContext actor;
    std::variant<ReadAccessPrepared, FinancialChange, ProvinceChange,
                 LedgerAccountStatusChange> detail;
    static constexpr int schemaVersion = 1;
};

} // namespace AccessControl

#endif
