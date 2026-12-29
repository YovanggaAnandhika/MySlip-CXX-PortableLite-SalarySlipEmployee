#pragma once

#include <QMetaObject>
#include <QPointer>
#include <QRunnable>
#include <QThreadPool>
#include <atomic>
#include <functional>
#include <memory>
#include <utility>

namespace salaryreport::core {

class AsyncTaskRunner {
public:
    static QThreadPool* workerPool() {
        static QThreadPool* pool = []() {
            auto* p = new QThreadPool();
            p->setMaxThreadCount(4);
            return p;
        }();
        return pool;
    }

    template <typename WorkFn, typename DoneFn>
    static void run(QObject* context, WorkFn&& work, DoneFn&& onDone) {
        using ResultType = std::invoke_result_t<std::decay_t<WorkFn>>;
        QPointer<QObject> guard(context);
        auto workFn = std::forward<WorkFn>(work);
        auto doneFn = std::forward<DoneFn>(onDone);

        auto* task = QRunnable::create([guard, workFn = std::move(workFn), doneFn = std::move(doneFn)]() mutable {
            if (!guard) return;
            ResultType result = workFn();
            if (!guard) return;
            QMetaObject::invokeMethod(
                guard,
                [guard, res = std::move(result), doneFn = std::move(doneFn)]() mutable {
                    if (guard) {
                        doneFn(std::move(res));
                    }
                },
                Qt::QueuedConnection);
        });
        task->setAutoDelete(true);
        workerPool()->start(task);
    }

    template <typename WorkFn, typename DoneFn>
    static void runLatest(QObject* context, const std::shared_ptr<std::atomic_uint64_t>& generation, WorkFn&& work,
                          DoneFn&& onDone) {
        using ResultType = std::invoke_result_t<std::decay_t<WorkFn>>;
        const uint64_t ticket = generation->fetch_add(1, std::memory_order_acq_rel) + 1;
        QPointer<QObject> guard(context);
        auto workFn = std::forward<WorkFn>(work);
        auto doneFn = std::forward<DoneFn>(onDone);

        auto* task = QRunnable::create(
            [guard, generation, ticket, workFn = std::move(workFn), doneFn = std::move(doneFn)]() mutable {
                if (!guard || generation->load(std::memory_order_acquire) != ticket) return;
                ResultType result = workFn();
                if (!guard || generation->load(std::memory_order_acquire) != ticket) return;
                QMetaObject::invokeMethod(
                    guard,
                    [guard, generation, ticket, res = std::move(result), doneFn = std::move(doneFn)]() mutable {
                        if (guard && generation->load(std::memory_order_acquire) == ticket) {
                            doneFn(std::move(res));
                        }
                    },
                    Qt::QueuedConnection);
            });
        task->setAutoDelete(true);
        workerPool()->start(task);
    }
};

} // namespace salaryreport::core
