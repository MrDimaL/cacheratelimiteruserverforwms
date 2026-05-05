#pragma once

#include <chrono>
#include <memory>
#include <string>

#include <userver/components/component.hpp>
#include <userver/storages/redis/client.hpp>
#include <userver/storages/redis/component.hpp>

struct RateLimitResult {
    bool allowed{};
    int limit{};
    int remaining{};
    int reset_after_seconds{};
};

class RateLimiter final : public userver::components::LoggableComponentBase {
public:
    static constexpr std::string_view kName = "rate-limiter";

    RateLimiter(const userver::components::ComponentConfig& config,
                const userver::components::ComponentContext& context);

    RateLimitResult Check(const std::string& key, int limit, std::chrono::seconds window) const;

private:
    std::shared_ptr<userver::storages::redis::Client> redis_client_;
    userver::storages::redis::CommandControl redis_cc_;
};
