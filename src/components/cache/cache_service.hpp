#pragma once

#include <chrono>
#include <memory>
#include <optional>
#include <string>

#include <userver/components/component.hpp>
#include <userver/storages/redis/client.hpp>
#include <userver/storages/redis/component.hpp>

class CacheService final : public userver::components::LoggableComponentBase {
public:
    static constexpr std::string_view kName = "cache-service";

    CacheService(const userver::components::ComponentConfig& config,
                 const userver::components::ComponentContext& context);

    std::optional<std::string> Get(const std::string& key) const;
    void Set(const std::string& key, const std::string& value, std::chrono::seconds ttl) const;
    void Delete(const std::string& key) const;

private:
    std::shared_ptr<userver::storages::redis::Client> redis_client_;
    userver::storages::redis::CommandControl redis_cc_;
};
