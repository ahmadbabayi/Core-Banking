#ifndef IPROVINCEREPOSITORY_H
#define IPROVINCEREPOSITORY_H

#include "../../domain/province.h"
#include <QVector>

#include <optional>

class IProvinceRepository
{
public:
    enum class SaveResult
    {
        Success,
        Conflict,
        CountryNotFound,
        DatabaseError
    };

    enum class FindResult
    {
        Found,
        NotFound,
        DatabaseError
    };

    enum class ListResult
    {
        Success,
        DatabaseError
    };

    enum class UpdateResult
    {
        Success,
        NotFound,
        Conflict,
        DatabaseError
    };

    virtual ~IProvinceRepository() = default;

    virtual SaveResult save(Province& province) = 0;

    virtual FindResult findById(
        long long id,
        Province& province
    ) = 0;

    virtual ListResult findAll(
        QVector<Province>& provinces
    ) = 0;

    virtual UpdateResult update(
        long long id,
        const std::optional<QString>& code,
        const std::optional<QString>& name,
        Province& province
    ) = 0;
};

#endif // IPROVINCEREPOSITORY_H
