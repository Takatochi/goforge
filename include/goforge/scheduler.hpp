#pragma once

/**
 * @file scheduler.hpp
 * @brief Forge Scheduler — cooperative periodic background job runner built on `gorun::select`
 *        with panic isolation, execution metrics, and sub-millisecond graceful Lifecycle cancellation.
 */

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "goforge/lifecycle.hpp"
#include "gorun/gorun.hpp"

namespace goforge::sched {

struct JobStats {
    std::string name;
    std::uint64_t runs{0};
    std::uint64_t failures{0};
    std::int64_t last_duration_us{0};
};

/**
 * @class Scheduler
 * @brief Runs named periodic jobs in lightweight `gorun` green routines with clean teardown.
 */
class Scheduler {
    struct Job {
        std::string name;
        std::chrono::milliseconds interval{std::chrono::seconds(60)};
        bool run_immediately{false};
        std::function<void(gorun::Context)> fn;
        std::atomic<std::uint64_t> runs{0};
        std::atomic<std::uint64_t> failures{0};
        std::atomic<std::int64_t> last_duration_us{0};
    };

    mutable gorun::Mutex mtx_;
    std::vector<std::shared_ptr<Job>> jobs_;
    std::atomic<bool> running_{false};
    gorun::Context ctx_{gorun::background()};
    gorun::CancelFunc cancel_{};
    gorun::WaitGroup wg_;
    std::function<void(std::string_view, const std::string&)> on_error_;

    void execute_once(const std::shared_ptr<Job>& job, gorun::Context ctx) {
        const auto t0 = std::chrono::steady_clock::now();
        try {
            if (job->fn) job->fn(ctx);
        } catch (const std::exception& ex) {
            job->failures.fetch_add(1, std::memory_order_relaxed);
            if (on_error_) on_error_(job->name, ex.what());
        } catch (...) {
            job->failures.fetch_add(1, std::memory_order_relaxed);
            if (on_error_) on_error_(job->name, "unknown exception");
        }
        const auto dt = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - t0
        ).count();
        job->last_duration_us.store(dt, std::memory_order_relaxed);
        job->runs.fetch_add(1, std::memory_order_relaxed);
    }

    void spawn_job(std::shared_ptr<Job> job, gorun::Context ctx) {
        wg_.add(1);
        gorun::go([this, job = std::move(job), ctx]() {
            GORUN_DEFER { wg_.done(); };
            if (job->run_immediately && !ctx.is_canceled()) {
                execute_once(job, ctx);
            }
            while (!ctx.is_canceled()) {
                bool fired = false;
                gorun::select(
                    gorun::on_timeout(job->interval, [&]() { fired = true; }),
                    ctx.on_done([&]() { fired = false; })
                );
                if (!fired || ctx.is_canceled()) break;
                execute_once(job, ctx);
            }
        });
    }

public:
    Scheduler() = default;
    ~Scheduler() { stop(); }

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    void set_error_handler(std::function<void(std::string_view, const std::string&)> cb) {
        on_error_ = std::move(cb);
    }

    /// Registers a periodic job. If the scheduler is already running, spawns it immediately.
    void every(std::chrono::milliseconds interval,
               std::string name,
               std::function<void(gorun::Context)> fn,
               bool run_immediately = false) {
        auto job = std::make_shared<Job>();
        job->name = std::move(name);
        job->interval = interval.count() > 0 ? interval : std::chrono::milliseconds(1);
        job->run_immediately = run_immediately;
        job->fn = std::move(fn);

        bool spawn_now = false;
        gorun::Context cur_ctx;
        {
            std::lock_guard lk(mtx_);
            jobs_.push_back(job);
            if (running_.load(std::memory_order_acquire)) {
                spawn_now = true;
                cur_ctx = ctx_;
            }
        }
        if (spawn_now) {
            spawn_job(std::move(job), std::move(cur_ctx));
        }
    }

    void start(gorun::Context parent_ctx = gorun::background()) {
        bool expected = false;
        if (!running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return;
        }
        std::vector<std::shared_ptr<Job>> snapshot;
        {
            std::lock_guard lk(mtx_);
            auto [c, cancel] = gorun::with_cancel(std::move(parent_ctx));
            ctx_ = std::move(c);
            cancel_ = std::move(cancel);
            snapshot = jobs_;
        }
        for (auto& job : snapshot) {
            spawn_job(job, ctx_);
        }
    }

    void stop() {
        bool expected = true;
        if (!running_.compare_exchange_strong(expected, false, std::memory_order_acq_rel)) {
            return;
        }
        gorun::CancelFunc cancel_fn;
        {
            std::lock_guard lk(mtx_);
            cancel_fn = cancel_;
        }
        if (cancel_fn) cancel_fn();
        wg_.wait();
    }

    void attach_lifecycle(Lifecycle& lc, std::string hook_name = "scheduler") {
        lc.append({
            .name = std::move(hook_name),
            .on_start = [this](gorun::Context) { start(gorun::background()); },
            .on_stop  = [this](gorun::Context) { stop(); }
        });
    }

    [[nodiscard]] std::vector<JobStats> stats() const {
        std::lock_guard lk(mtx_);
        std::vector<JobStats> out;
        out.reserve(jobs_.size());
        for (const auto& j : jobs_) {
            out.push_back(JobStats{
                .name = j->name,
                .runs = j->runs.load(std::memory_order_relaxed),
                .failures = j->failures.load(std::memory_order_relaxed),
                .last_duration_us = j->last_duration_us.load(std::memory_order_relaxed)
            });
        }
        return out;
    }

    [[nodiscard]] bool is_running() const noexcept { return running_.load(std::memory_order_acquire); }
};

} // namespace goforge::sched
