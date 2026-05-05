#include "cache_service.hpp"

#include <chrono>

#include <userver/components/component_context.hpp>

CacheService::CacheService(const userver::components::ComponentConfig& config,
                           const userver::components::ComponentContext& context)
    : userver::components::LoggableComponentBase(config, context),
      redis_client_(context.FindComponent<userver::components::Redis>("redis-cache").GetClient("cache")),
      redis_cc_{std::chrono::seconds{2}, std::chrono::seconds{5}, 2} {}

std::optional<std::string> CacheService::Get(const std::string& key) const {
    return redis_client_->Get(key, redis_cc_).Get();
}

void CacheService::Set(const std::string& key, const std::string& value, std::chrono::seconds ttl) const {
    redis_client_->Set(key, value, std::chrono::duration_cast<std::chrono::milliseconds>(ttl), redis_cc_).Get();
}

void CacheService::Delete(const std::string& key) const {
    redis_client_->Del(key, redis_cc_).Get();
}
