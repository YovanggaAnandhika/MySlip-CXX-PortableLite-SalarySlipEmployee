#pragma once

#include <QVector>

namespace salaryreport::modules {

template <typename T>
struct PagedResult {
    QVector<T> items;
    int totalCount{0};
};

} // namespace salaryreport::modules
