#pragma once

#include "database/DatabaseManager.h"
#include "modules/common/PagedResult.h"
#include "modules/salary/SalaryModels.h"

namespace salaryreport::modules::salary {

class SalaryRepository {
public:
    QVector<InvoiceSalaryRecord> listBatches(const QString& corpId, const QString& branchId) const;
    PagedResult<InvoiceSalaryRecord> listBatchesPaged(const QString& corpId, const QString& branchId, int limit,
                                                      int offset) const;
    bool getBatchById(const QString& batchId, InvoiceSalaryRecord& outBatch) const;
    database::DbResult createBatchWithItems(InvoiceSalaryRecord& batch, QVector<InvoiceSalaryItemRecord>& items);
    database::DbResult saveBatchHeader(InvoiceSalaryRecord& batch);
    database::DbResult deleteBatch(const QString& batchId);

    QVector<InvoiceSalaryItemRecord> listBatchItems(const QString& batchId) const;
    PagedResult<InvoiceSalaryItemRecord> listBatchItemsPaged(const QString& batchId, int limit, int offset) const;
    bool getItemWithChildren(const QString& itemId, InvoiceSalaryItemRecord& outItem) const;
    database::DbResult upsertManualBatchItem(const QString& batchId, InvoiceSalaryItemRecord& item);
    database::DbResult updateItemEmailAddress(const QString& itemId, const QString& email);
    database::DbResult updateItemEmailStatus(const QString& itemId, const QString& status, const QString& errorMsg);
    database::DbResult markPdfDownloaded(const QString& itemId);
    database::DbResult refreshBatchStatus(const QString& batchId);
};

} // namespace salaryreport::modules::salary
