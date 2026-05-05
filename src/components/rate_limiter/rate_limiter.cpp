#include "rate_limiter.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#include <userver/components/component_context.hpp>

RateLimiter::RateLimiter(const userver::components::ComponentConfig& config,
                         const userver::components::ComponentContext& context)
    : userver::components::LoggableComponentBase(config, context),
      redis_client_(context.FindComponent<userver::components::Redis>("redis-cache").GetClient("cache")),
      redis_cc_{std::chrono::seconds{2}, std::chrono::seconds{5}, 2} {}

RateLimitResult RateLimiter::Check(const std::string& key, int limit, std::chrono::seconds window) const {
    const std::string script = R"(
        local current = redis.call('INCR', KEYS[1])
        if current == 1 then
            redis.call('EXPIRE', KEYS[1], ARGV[1])
        end
        local ttl = redis.call('TTL', KEYS[1])
        return {tostring(current), tostring(ttl)}
    )";

    const auto values = redis_client_
                            ->Eval<std::vector<std::string>>( script, {key}, {std::to_string(window.count())}, redis_cc_).Get();
    const int current = std::stoi(values[0]);
    const int ttl = std::stoi(values[1]);

    return RateLimitResult{
        .allowed = current <= limit,
        .limit = limit,
        .remaining = std::max(0, limit - current),
        .reset_after_seconds = ttl > 0 ? ttl : static_cast<int>(window.count())
    };
}