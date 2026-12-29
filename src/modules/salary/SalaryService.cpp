#include "modules/salary/SalaryService.h"

using namespace Qt::StringLiterals;

namespace salaryreport::modules::salary {

QString SalaryService::monthNameId(int month) {
    static const QStringList months = {
        u"Januari"_s, u"Februari"_s, u"Maret"_s, u"April"_s, u"Mei"_s, u"Juni"_s,
        u"Juli"_s, u"Agustus"_s, u"September"_s, u"Oktober"_s, u"November"_s, u"Desember"_s};
    if (month >= 1 && month <= 12) return months[month - 1];
    return u"Bulan %1"_s.arg(month);
}

} // namespace salaryreport::modules::salary
