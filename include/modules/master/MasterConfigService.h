#pragma once

#include "modules/master/MasterConfigRepository.h"

namespace salaryreport::modules::master {

class MasterConfigService {
public:
    MasterConfigRepository& repo() { return repo_; }
    const MasterConfigRepository& repo() const { return repo_; }

private:
    MasterConfigRepository repo_;
};

} // namespace salaryreport::modules::master
