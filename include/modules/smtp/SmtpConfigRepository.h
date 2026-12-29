#pragma once

#include "database/DatabaseManager.h"
#include "modules/common/PagedResult.h"
#include "modules/smtp/SmtpModels.h"

namespace salaryreport::modules::smtp {

class SmtpConfigRepository {
public:
    QVector<SmtpConfigRecord> listConfigs(const QString& corpId, const QString& branchId) const;
    PagedResult<SmtpConfigRecord> listConfigsPaged(const QString& corpId, const QString& branchId, int limit,
                                                   int offset) const;
    database::DbResult upsertConfig(SmtpConfigRecord& cfg);
    database::DbResult deleteConfig(const QString& id);
};

} // namespace salaryreport::modules::smtp
