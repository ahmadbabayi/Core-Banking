#ifndef HTTPROUTER_H
#define HTTPROUTER_H

#include "customercontroller.h"
#include "currencycontroller.h"
#include "countrycontroller.h"
#include "provincecontroller.h"
#include "citycontroller.h"
#include "branchcontroller.h"
#include "accounttypecontroller.h"
#include "productcontroller.h"
#include "productledgermappingcontroller.h"
#include "ledgeraccountcontroller.h"
#include "accountcontroller.h"
#include "accountopeningcontroller.h"
#include "transfercontroller.h"
#include "depositcontroller.h"
#include "withdrawalcontroller.h"
#include "holdcontroller.h"
#include "reversalcontroller.h"
#include "accountstatementcontroller.h"
#include "journalquerycontroller.h"
#include "transactionquerycontroller.h"
#include "ledgerinquirycontroller.h"
#include "trialbalancecontroller.h"

#include "../application/contracts/actorcontext.h"

#include <optional>

class HttpRouter
{
public:
    HttpRouter(
        CustomerController& customerController,
        CurrencyController& currencyController,
        CountryController& countryController,
        ProvinceController& provinceController,
        CityController& cityController,
        BranchController& branchController,
        AccountTypeController& accountTypeController,
        ProductController& productController,
        ProductLedgerMappingController& productLedgerMappingController,
        LedgerAccountController& ledgerAccountController,
        AccountController& accountController,
        AccountOpeningController& accountOpeningController);

    void setTransferController(TransferController* controller);
    void setDepositController(DepositController* controller);
    void setWithdrawalController(WithdrawalController* controller);
    void setHoldController(HoldController* controller);
    void setReversalController(ReversalController* controller);
    void setAccountStatementController(AccountStatementController* controller);
    void setJournalQueryController(JournalQueryController* controller);
    void setTransactionQueryController(TransactionQueryController* controller);
    void setLedgerInquiryController(LedgerInquiryController* controller);
    void setTrialBalanceController(TrialBalanceController* controller);

    HttpResponse route(
        const QByteArray& method,
        const QByteArray& path,
        const QByteArray& query,
        const QByteArray& body,
        const std::optional<AccessControl::ActorContext>& actor,
        const std::optional<AccessControl::ActorContext>& attribution = std::nullopt);

private:
    CustomerController& customerController;
    CurrencyController& currencyController;
    CountryController& countryController;
    ProvinceController& provinceController;
    CityController& cityController;
    BranchController& branchController;
    AccountTypeController& accountTypeController;
    ProductController& productController;
    ProductLedgerMappingController& productLedgerMappingController;
    LedgerAccountController& ledgerAccountController;
    AccountController& accountController;
    AccountOpeningController& accountOpeningController;

    TransferController* transferController = nullptr;
    DepositController* depositController = nullptr;
    WithdrawalController* withdrawalController = nullptr;
    HoldController* holdController = nullptr;
    ReversalController* reversalController = nullptr;
    AccountStatementController* accountStatementController = nullptr;
    JournalQueryController* journalQueryController = nullptr;
    TransactionQueryController* transactionQueryController = nullptr;
    LedgerInquiryController* ledgerInquiryController = nullptr;
    TrialBalanceController* trialBalanceController = nullptr;
};

#endif // HTTPROUTER_H
