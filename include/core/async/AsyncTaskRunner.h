#pragma once

#include <QMetaObject>
#include <QPointer>
#include <QThread>
#include <functional>
#include <utility>

namespace salaryreport::core {

class AsyncTaskRunner {
public:
    template <typename WorkFn, typename DoneFn>
    static void run(QObject* context, WorkFn&& work, DoneFn&& onDone) {
        using ResultType = std::invoke_result_t<std::decay_t<WorkFn>>;
        QPointer<QObject> guard(context);
        auto workFn = std::forward<WorkFn>(work);
        auto doneFn = std::forward<DoneFn>(onDone);

        QThread* thread = QThread::create([guard, workFn = std::move(workFn), doneFn = std::move(doneFn)]() mutable {
            ResultType result = workFn();
            if (!guard) {
                return;
            }
            QMetaObject::invokeMethod(
                guard,
                [guard, res = std::move(result), doneFn = std::move(doneFn)]() mutable {
                    if (guard) {
                        doneFn(std::move(res));
                    }
                },
                Qt::QueuedConnection);
        });
        QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
        thread->start();
    }
};

} // namespace salaryreport::core
