#pragma once

#include "modules/salary/SalaryRepository.h"

namespace salaryreport::modules::salary {

class SalaryService {
public:
    SalaryRepository& repo() { return repo_; }
    const SalaryRepository& repo() const { return repo_; }

    static QString monthNameId(int month);

private:
    SalaryRepository repo_;
};

} // namespace salaryreport::modules::salary
