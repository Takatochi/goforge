#pragma once

/**
 * @file event_bus.hpp
 * @brief Forge Bus — typed, fiber-backed in-process Pub/Sub event bus built on `gorun::Channel`
 *        with both synchronous and non-blocking async dispatch plus graceful Lifecycle draining.
 */

#include <any>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

#include "goforge/json.hpp"
#include "goforge/lifecycle.hpp"
#include "gorun/gorun.hpp"

namespace goforge::bus {

using SubscriptionId = std::uint64_t;

/**
 * @class EventBus
 * @brief Cooperative fiber-safe event bus supporting both strongly-typed C++ events (`publish<E>`)
 *        and string-topic JSON events (`publish_topic`).
 */
class EventBus {
    struct Envelope {
        std::type_index type{typeid(void)};
        std::string topic;
        std::any payload;
        Json json_payload;
        bool is_topic{false};
    };

    struct TypedSub {
        SubscriptionId id{0};
        std::function<void(const std::any&)> fn;
    };

    struct TopicSub {
        SubscriptionId id{0};
        std::function<void(const Json&)> fn;
    };

    std::size_t queue_capacity_{1024};
    mutable gorun::Mutex sub_mtx_;
    std::unordered_map<std::type_index, std::vector<TypedSub>> typed_subs_;
    std::unordered_map<std::string, std::vector<TopicSub>> topic_subs_;

    std::atomic<SubscriptionId> next_sub_id_{1};
    std::atomic<std::uint64_t> published_{0};
    std::atomic<std::uint64_t> delivered_{0};
    std::atomic<std::uint64_t> errors_{0};
    std::atomic<bool> running_{false};

    std::shared_ptr<gorun::Channel<Envelope>> ch_;
    gorun::WaitGroup worker_wg_;
    std::function<void(std::string_view, const std::string&)> on_error_;

    void dispatch_envelope(const Envelope& env) {
        if (env.is_topic) {
            std::vector<TopicSub> subs;
            {
                std::lock_guard lk(sub_mtx_);
                if (auto it = topic_subs_.find(env.topic); it != topic_subs_.end()) {
                    subs = it->second;
                }
            }
            for (const auto& s : subs) {
                try {
                    s.fn(env.json_payload);
                    delivered_.fetch_add(1, std::memory_order_relaxed);
                } catch (const std::exception& ex) {
                    errors_.fetch_add(1, std::memory_order_relaxed);
                    if (on_error_) on_error_(env.topic, ex.what());
                } catch (...) {
                    errors_.fetch_add(1, std::memory_order_relaxed);
                    if (on_error_) on_error_(env.topic, "unknown exception");
                }
            }
            return;
        }

        std::vector<TypedSub> subs;
        {
            std::lock_guard lk(sub_mtx_);
            if (auto it = typed_subs_.find(env.type); it != typed_subs_.end()) {
                subs = it->second;
            }
        }
        for (const auto& s : subs) {
            try {
                s.fn(env.payload);
                delivered_.fetch_add(1, std::memory_order_relaxed);
            } catch (const std::exception& ex) {
                errors_.fetch_add(1, std::memory_order_relaxed);
                if (on_error_) on_error_(env.type.name(), ex.what());
            } catch (...) {
                errors_.fetch_add(1, std::memory_order_relaxed);
                if (on_error_) on_error_(env.type.name(), "unknown exception");
            }
        }
    }

public:
    explicit EventBus(std::size_t queue_capacity = 1024)
        : queue_capacity_(queue_capacity > 0 ? queue_capacity : 64) {}

    ~EventBus() {
        stop();
    }

    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;

    void set_error_handler(std::function<void(std::string_view, const std::string&)> cb) {
        on_error_ = std::move(cb);
    }

    /// Starts the background fiber dispatcher (idempotent).
    void start() {
        bool expected = false;
        if (!running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return;
        }
        ch_ = std::make_shared<gorun::Channel<Envelope>>(queue_capacity_);
        auto local_ch = ch_;
        worker_wg_.add(1);
        gorun::go([this, local_ch]() {
            GORUN_DEFER { worker_wg_.done(); };
            while (auto env = local_ch->recv()) {
                dispatch_envelope(*env);
            }
        });
    }

    /// Closes the event channel and waits until every queued event has been delivered cleanly.
    void stop() {
        bool expected = true;
        if (!running_.compare_exchange_strong(expected, false, std::memory_order_acq_rel)) {
            return;
        }
        if (ch_) ch_->close();
        worker_wg_.wait();
        ch_.reset();
    }

    void attach_lifecycle(Lifecycle& lc, std::string hook_name = "event-bus") {
        lc.append({
            .name = std::move(hook_name),
            .on_start = [this](gorun::Context) { start(); },
            .on_stop  = [this](gorun::Context) { stop(); }
        });
    }

    template <typename Event>
    SubscriptionId subscribe(std::function<void(const Event&)> handler) {
        const SubscriptionId id = next_sub_id_.fetch_add(1, std::memory_order_relaxed);
        std::lock_guard lk(sub_mtx_);
        typed_subs_[std::type_index(typeid(Event))].push_back(TypedSub{
            id,
            [fn = std::move(handler)](const std::any& a) {
                fn(std::any_cast<const Event&>(a));
            }
        });
        return id;
    }

    SubscriptionId subscribe_topic(std::string topic, std::function<void(const Json&)> handler) {
        const SubscriptionId id = next_sub_id_.fetch_add(1, std::memory_order_relaxed);
        std::lock_guard lk(sub_mtx_);
        topic_subs_[std::move(topic)].push_back(TopicSub{id, std::move(handler)});
        return id;
    }

    bool unsubscribe(SubscriptionId id) {
        std::lock_guard lk(sub_mtx_);
        bool removed = false;
        for (auto& [_, vec] : typed_subs_) {
            auto old_sz = vec.size();
            std::erase_if(vec, [id](const TypedSub& s) { return s.id == id; });
            if (vec.size() != old_sz) removed = true;
        }
        for (auto& [_, vec] : topic_subs_) {
            auto old_sz = vec.size();
            std::erase_if(vec, [id](const TopicSub& s) { return s.id == id; });
            if (vec.size() != old_sz) removed = true;
        }
        return removed;
    }

    /// Publishes a typed event asynchronously (if started) or inline synchronously (if not started).
    template <typename Event>
    void publish(Event ev) {
        published_.fetch_add(1, std::memory_order_relaxed);
        Envelope env;
        env.type = std::type_index(typeid(Event));
        env.payload = std::move(ev);
        env.is_topic = false;
        if (running_.load(std::memory_order_acquire) && ch_) {
            ch_->send(std::move(env));
        } else {
            dispatch_envelope(env);
        }
    }

    /// Publishes a typed event synchronously on the caller's green routine.
    template <typename Event>
    void publish_sync(const Event& ev) {
        published_.fetch_add(1, std::memory_order_relaxed);
        Envelope env;
        env.type = std::type_index(typeid(Event));
        env.payload = ev;
        env.is_topic = false;
        dispatch_envelope(env);
    }

    /// Publishes a JSON payload to a string topic.
    void publish_topic(std::string topic, Json payload) {
        published_.fetch_add(1, std::memory_order_relaxed);
        Envelope env;
        env.topic = std::move(topic);
        env.json_payload = std::move(payload);
        env.is_topic = true;
        if (running_.load(std::memory_order_acquire) && ch_) {
            ch_->send(std::move(env));
        } else {
            dispatch_envelope(env);
        }
    }

    [[nodiscard]] std::uint64_t published_count() const noexcept { return published_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t delivered_count() const noexcept { return delivered_.load(std::memory_order_relaxed); }
    [[nodiscard]] std::uint64_t error_count() const noexcept { return errors_.load(std::memory_order_relaxed); }
    [[nodiscard]] bool is_running() const noexcept { return running_.load(std::memory_order_acquire); }

    [[nodiscard]] std::size_t subscriber_count() const {
        std::lock_guard lk(sub_mtx_);
        std::size_t total = 0;
        for (const auto& [_, vec] : typed_subs_) total += vec.size();
        for (const auto& [_, vec] : topic_subs_) total += vec.size();
        return total;
    }
};

} // namespace goforge::bus
