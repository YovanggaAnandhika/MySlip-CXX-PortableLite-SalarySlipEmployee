#pragma once

#include "modules/organization/OrganizationRepository.h"

namespace salaryreport::modules::organization {

class OrganizationService {
public:
    OrganizationRepository& repo() { return repo_; }
    const OrganizationRepository& repo() const { return repo_; }

private:
    OrganizationRepository repo_;
};

} // namespace salaryreport::modules::organization
