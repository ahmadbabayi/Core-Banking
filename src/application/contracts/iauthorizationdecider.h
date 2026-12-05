#ifndef COREBANKING_IAUTHORIZATIONDECIDER_H
#define COREBANKING_IAUTHORIZATIONDECIDER_H

#include "actorcontext.h"

#include <QDate>
#include <QDateTime>
#include <QtGlobal>
#include <variant>

namespace AccessControl {

struct TimeRange { QDateTime from; QDateTime to; };
struct DateRange { QDate from; QDate to; };

// Distinct alternatives bind each operation to its own scope; callers cannot
// pair an action enum with an unrelated resource kind.
struct Deposit { qint64 destinationAccountId; };
struct Withdraw { qint64 sourceAccountId; };
struct Transfer { qint64 sourceAccountId; qint64 destinationAccountId; };
struct ReverseTransaction { qint64 originalTransactionId; };
struct ReadAccountStatement { qint64 accountId; TimeRange range; };
struct ReadTransaction { qint64 transactionId; };
struct ReadFullJournal { qint64 journalId; };
struct ReadLedgerActivity { qint64 ledgerAccountId; DateRange range; };
struct ReadTrialBalance { qint64 currencyId; DateRange range; };
struct UpdateProvince { qint64 provinceId; };
struct ChangeLedgerAccountStatus { qint64 ledgerAccountId; };

using ScopedOperation = std::variant<Deposit, Withdraw, Transfer, ReverseTransaction,
                                     ReadAccountStatement, ReadTransaction, ReadFullJournal,
                                     ReadLedgerActivity, ReadTrialBalance, UpdateProvince,
                                     ChangeLedgerAccountStatus>;

enum class AuthorizationDecision { Denied, Unavailable, Allowed };

class IAuthorizationDecider
{
public:
    virtual ~IAuthorizationDecider() = default;

    // Only Allowed permits continuation, and only for this exact operation.
    // The caller must supply validated identifiers and query bounds and must
    // not return results wider than the authorized scope. Policies may need to
    // resolve related data (e.g. accounts of the original transaction).
    virtual AuthorizationDecision authorize(const ActorContext& actor,
                                            const ScopedOperation& operation) = 0;
};

} // namespace AccessControl

#endif
