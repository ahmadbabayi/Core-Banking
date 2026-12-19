cmake_minimum_required(VERSION 3.16)

project(CoreBanking
    VERSION 0.1
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt5 REQUIRED COMPONENTS Core Sql Network)
find_package(OpenSSL REQUIRED)

set(COREBANKING_SOURCES
    src/application/accountservice.h
    src/application/accountservice.cpp
    src/application/accountnumbergenerator.h
    src/application/accountnumbergenerator.cpp
    src/application/branchservice.h
    src/application/branchservice.cpp
    src/application/cityservice.h
    src/application/cityservice.cpp
    src/application/customerservice.h
    src/application/customerservice.cpp
    src/application/customernumbergenerator.h
    src/application/customernumbergenerator.cpp
    src/application/currencyservice.h
    src/application/currencyservice.cpp
    src/application/countryservice.h
    src/application/countryservice.cpp
    src/application/transferservice.h
    src/application/transferservice.cpp
    src/application/provinceservice.h
    src/application/provinceservice.cpp
    src/application/accounttypeservice.h
    src/application/accounttypeservice.cpp
    src/application/productservice.h
    src/application/productservice.cpp
    src/application/productledgermappingservice.h
    src/application/productledgermappingservice.cpp
    src/application/ledgeraccountservice.h
    src/application/ledgeraccountservice.cpp
    src/application/accountopeningservice.h
    src/application/accountopeningservice.cpp
    src/application/depositservice.h
    src/application/depositservice.cpp
    src/application/depositauthorizationdecider.h
    src/application/depositauthorizationdecider.cpp
    src/application/withdrawalservice.h
    src/application/withdrawalservice.cpp
    src/application/feeservice.h
    src/application/feeservice.cpp
    src/application/reversalservice.h
    src/application/reversalservice.cpp
    src/application/transactionservice.h
    src/application/transactionservice.cpp
    src/application/transactionqueryservice.h
    src/application/transactionqueryservice.cpp
    src/application/accountstatementservice.h
    src/application/accountstatementservice.cpp
    src/application/journalqueryservice.h
    src/application/journalqueryservice.cpp
    src/application/ledgerinquiryservice.h
    src/application/ledgerinquiryservice.cpp
    src/application/trialbalanceservice.h
    src/application/trialbalanceservice.cpp
    src/application/reconciliationservice.h
    src/application/reconciliationservice.cpp
    src/application/contracts/operationerror.h
    src/application/contracts/icardrepository.h
    src/application/contracts/iaccesstokenvalidator.h
    src/application/accesstokenvalidator.h
    src/application/accesstokenvalidator.cpp
    src/application/contracts/iaccountstaterepository.h
    src/application/contracts/ibalancerepository.h
    src/application/contracts/iholdrepository.h
    src/application/contracts/ijournalrepository.h
    src/application/contracts/ijournalqueryrepository.h
    src/application/contracts/iledgerinquiryrepository.h
    src/application/contracts/itrialbalancerepository.h
    src/application/contracts/ireconciliationrepository.h
    src/application/contracts/itransactionrepository.h
    src/application/contracts/itransactionunitofwork.h
    src/application/contracts/ioverdraftpolicyrepository.h
    src/application/contracts/ioverdraftpolicyunitofwork.h
    src/application/holdservice.h
    src/application/holdservice.cpp
    src/application/cardservice.h
    src/application/cardservice.cpp
    src/application/overdraftpolicyservice.h
    src/application/overdraftpolicyservice.cpp

    src/domain/account.cpp
    src/domain/account.h
    src/domain/card.cpp
    src/domain/card.h
    src/domain/accountbalance.h
    src/domain/accountbalance.cpp
    src/domain/branch.h
    src/domain/branch.cpp
    src/domain/city.h
    src/domain/city.cpp
    src/domain/customer.cpp
    src/domain/customer.h
    src/domain/currency.h
    src/domain/currency.cpp
    src/domain/country.h
    src/domain/country.cpp
    src/domain/transaction.cpp
    src/domain/transaction.h
    src/domain/transactionentry.h
    src/domain/transactionentry.cpp
    src/domain/transfer.h
    src/domain/transfer.cpp
    src/domain/journal.h
    src/domain/journal.cpp
    src/domain/journalentry.h
    src/domain/journalentry.cpp
    src/domain/province.h
    src/domain/province.cpp
    src/domain/accounttype.h
    src/domain/accounttype.cpp
    src/domain/product.h
    src/domain/product.cpp
    src/domain/productledgermapping.h
    src/domain/ledgeraccount.h

    src/infrastructure/repository/accountbalancerepository.h
    src/infrastructure/repository/accountbalancerepository.cpp
    src/infrastructure/repository/accountstaterepository.h
    src/infrastructure/repository/accountstaterepository.cpp
    src/infrastructure/repository/cardrepository.h
    src/infrastructure/repository/cardrepository.cpp
    src/infrastructure/repository/accountownershipfactsrepository.h
    src/infrastructure/repository/accountownershipfactsrepository.cpp
    src/infrastructure/repository/balancerepository.h
    src/infrastructure/repository/balancerepository.cpp
    src/infrastructure/repository/holdrepository.h
    src/infrastructure/repository/holdrepository.cpp
    src/infrastructure/repository/accountrepository.h
    src/infrastructure/repository/accountrepository.cpp
    src/infrastructure/repository/iaccountbalancerepository.h
    src/infrastructure/repository/iaccountrepository.h
    src/infrastructure/repository/ibranchrepository.h
    src/infrastructure/repository/icityrepository.h
    src/infrastructure/repository/icustomerrepository.h
    src/infrastructure/repository/icurrencyrepository.h
    src/infrastructure/repository/icountryrepository.h
    src/infrastructure/repository/itransferrepository.h
    src/infrastructure/repository/itransactionentryrepository.h
    src/infrastructure/repository/ijournalentryrepository.h
    src/infrastructure/repository/iprovincerepository.h
    src/infrastructure/repository/iaccounttyperepository.h
    src/infrastructure/repository/iproductrepository.h
    src/infrastructure/repository/iproductledgermappingrepository.h
    src/infrastructure/repository/iledgeraccountrepository.h

    src/infrastructure/repository/branchrepository.h
    src/infrastructure/repository/branchrepository.cpp
    src/infrastructure/repository/cityrepository.h
    src/infrastructure/repository/cityrepository.cpp
    src/infrastructure/repository/customerrepository.h
    src/infrastructure/repository/customerrepository.cpp
    src/infrastructure/repository/currencyrepository.h
    src/infrastructure/repository/currencyrepository.cpp
    src/infrastructure/repository/countryrepository.h
    src/infrastructure/repository/countryrepository.cpp
    src/infrastructure/repository/transactionrepository.h
    src/infrastructure/repository/transactionrepository.cpp
    src/infrastructure/repository/auditeventrepository.h
    src/infrastructure/repository/auditeventrepository.cpp
    src/infrastructure/repository/transactionentryrepository.h
    src/infrastructure/repository/transactionentryrepository.cpp
    src/infrastructure/repository/transferrepository.h
    src/infrastructure/repository/transferrepository.cpp
    src/infrastructure/repository/journalrepository.h
    src/infrastructure/repository/journalrepository.cpp
    src/infrastructure/repository/journalqueryrepository.h
    src/infrastructure/repository/journalqueryrepository.cpp
    src/infrastructure/repository/ledgerinquiryrepository.h
    src/infrastructure/repository/ledgerinquiryrepository.cpp
    src/infrastructure/repository/trialbalancerepository.h
    src/infrastructure/repository/trialbalancerepository.cpp
    src/infrastructure/repository/reconciliationjsonparser.h
    src/infrastructure/repository/reconciliationrepository.h
    src/infrastructure/repository/reconciliationrepository.cpp
    src/infrastructure/repository/journalentryrepository.h
    src/infrastructure/repository/journalentryrepository.cpp
    src/infrastructure/repository/provincerepository.h
    src/infrastructure/repository/provincerepository.cpp
    src/infrastructure/repository/accounttyperepository.h
    src/infrastructure/repository/accounttyperepository.cpp
    src/infrastructure/repository/productrepository.h
    src/infrastructure/repository/productrepository.cpp
    src/infrastructure/repository/productledgermappingrepository.h
    src/infrastructure/repository/productledgermappingrepository.cpp
    src/infrastructure/repository/ledgeraccountrepository.h
    src/infrastructure/repository/ledgeraccountrepository.cpp
    src/infrastructure/repository/overdraftpolicyrepository.h
    src/infrastructure/repository/overdraftpolicyrepository.cpp


    src/infrastructure/database.h
    src/infrastructure/database.cpp
    src/infrastructure/unitofwork.h
    src/infrastructure/unitofwork.cpp
    src/infrastructure/overdraftpolicyunitofwork.h
    src/infrastructure/overdraftpolicyunitofwork.cpp

    src/web/httpserver.h
    src/web/httpserver.cpp
    src/web/httprouter.h
    src/web/httprouter.cpp
    src/web/httpresponse.h
    src/web/actorcontextresolver.h
    src/web/testactorcontextresolver.h
    src/web/testactorcontextresolver.cpp
    src/web/financialidentitygate.h
    src/web/financialidentitygate.cpp
    src/web/branchcontroller.h
    src/web/branchcontroller.cpp
    src/web/citycontroller.h
    src/web/citycontroller.cpp
    src/web/customercontroller.h
    src/web/customercontroller.cpp
    src/web/currencycontroller.h
    src/web/currencycontroller.cpp
    src/web/countrycontroller.h
    src/web/countrycontroller.cpp
    src/web/apiresponse.h
    src/web/apiresponse.cpp
    src/web/provincecontroller.h
    src/web/provincecontroller.cpp
    src/web/accounttypecontroller.h
    src/web/accounttypecontroller.cpp
    src/web/productcontroller.h
    src/web/productcontroller.cpp
    src/web/productledgermappingcontroller.h
    src/web/productledgermappingcontroller.cpp
    src/web/ledgeraccountcontroller.h
    src/web/ledgeraccountcontroller.cpp
    src/web/accountopeningcontroller.h
    src/web/accountopeningcontroller.cpp
    src/web/accountcontroller.h
    src/web/accountcontroller.cpp
    src/web/transfercontroller.h
    src/web/transfercontroller.cpp
    src/web/depositcontroller.h
    src/web/depositcontroller.cpp
    src/web/withdrawalcontroller.h
    src/web/withdrawalcontroller.cpp
    src/web/holdcontroller.h
    src/web/holdcontroller.cpp
    src/web/reversalcontroller.h
    src/web/reversalcontroller.cpp
    src/web/accountstatementcontroller.h
    src/web/accountstatementcontroller.cpp
    src/web/journalquerycontroller.h
    src/web/journalquerycontroller.cpp
    src/web/transactionquerycontroller.h
    src/web/transactionquerycontroller.cpp
    src/web/ledgerinquirycontroller.h
    src/web/ledgerinquirycontroller.cpp
    src/web/trialbalancecontroller.h
    src/web/trialbalancecontroller.cpp
)

# Development-only transaction attribution. Default OFF so the normal build
# never wires the fixed development test actor. Enable it only through a local
# build configuration (Qt Creator CMake configuration or -D on the command
# line); never commit an enabled preset. The compile definition is scoped to
# the CoreBanking executable only.
option(COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION
    "Wire the development-only test actor attribution resolver (local development only)"
    OFF)

add_executable(CoreBanking
    src/main.cpp
    ${COREBANKING_SOURCES}
)

target_link_libraries(CoreBanking
    PRIVATE
        Qt5::Core
        Qt5::Sql
        Qt5::Network
        OpenSSL::Crypto
)

if(COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION)
    target_compile_definitions(CoreBanking
        PRIVATE COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=1)
endif()

# Opt-in, offline, fake-based tests. Disabled by default so the normal
# application build and its targets are unchanged. Configure a separate build
# directory outside the checkout with -DCOREBANKING_OFFLINE_TESTS=ON.
option(COREBANKING_OFFLINE_TESTS
    "Build offline fake-based test executables" OFF)

if(COREBANKING_OFFLINE_TESTS)
    enable_testing()

    add_library(CoreBankingOfflineLib STATIC ${COREBANKING_SOURCES})
    target_include_directories(CoreBankingOfflineLib
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(CoreBankingOfflineLib
        PUBLIC
            Qt5::Core
            Qt5::Sql
            Qt5::Network
            OpenSSL::Crypto
    )

    add_executable(deposit_orchestration_test
        tests/deposit_orchestration_test.cpp)
    target_link_libraries(deposit_orchestration_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME deposit_orchestration_test
        COMMAND deposit_orchestration_test)

    add_executable(statement_http_500_test
        tests/statement_http_500_test.cpp)
    target_link_libraries(statement_http_500_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME statement_http_500_test
        COMMAND statement_http_500_test)

    add_executable(test_actor_context_resolver_test
        tests/test_actor_context_resolver_test.cpp)
    target_link_libraries(test_actor_context_resolver_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME test_actor_context_resolver_test
        COMMAND test_actor_context_resolver_test)

    add_executable(account_ownership_facts_test
        tests/account_ownership_facts_test.cpp)
    target_link_libraries(account_ownership_facts_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME account_ownership_facts_test
        COMMAND account_ownership_facts_test)

    add_executable(access_token_validator_test
        tests/access_token_validator_test.cpp)
    target_link_libraries(access_token_validator_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME access_token_validator_test
        COMMAND access_token_validator_test)

    add_executable(transfer_actor_attribution_test
        tests/transfer_actor_attribution_test.cpp)
    target_link_libraries(transfer_actor_attribution_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME transfer_actor_attribution_test
        COMMAND transfer_actor_attribution_test)

    add_executable(withdrawal_orchestration_test
        tests/withdrawal_orchestration_test.cpp)
    target_link_libraries(withdrawal_orchestration_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME withdrawal_orchestration_test
        COMMAND withdrawal_orchestration_test)

    add_executable(reversal_withdrawal_orchestration_test
        tests/reversal_withdrawal_orchestration_test.cpp)
    target_link_libraries(reversal_withdrawal_orchestration_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME reversal_withdrawal_orchestration_test
        COMMAND reversal_withdrawal_orchestration_test)

    add_executable(card_lifecycle_test
        tests/card_lifecycle_test.cpp)
    target_link_libraries(card_lifecycle_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME card_lifecycle_test
        COMMAND card_lifecycle_test)

    add_executable(card_persistence_test
        tests/card_persistence_test.cpp)
    target_link_libraries(card_persistence_test
        PRIVATE CoreBankingOfflineLib)
    add_test(NAME card_persistence_test
        COMMAND card_persistence_test)
endif()
