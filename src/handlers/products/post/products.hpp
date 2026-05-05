#pragma once

#include <userver/server/handlers/http_handler_json_base.hpp>
#include <userver/storages/postgres/cluster.hpp>
#include <components/cache/cache_service.hpp>
#include <components/rate_limiter/rate_limiter.hpp>

class ProductsCreateHandler final
    : public userver::server::handlers::HttpHandlerJsonBase {
public:
    static constexpr std::string_view kName = "handler-products-create";

    ProductsCreateHandler(const userver::components::ComponentConfig& config,
                          const userver::components::ComponentContext& context);

    userver::formats::json::Value HandleRequestJsonThrow(
        const userver::server::http::HttpRequest& request,
        const userver::formats::json::Value& request_json,
        userver::server::request::RequestContext& context) const override;

private:
    userver::storages::postgres::ClusterPtr pg_cluster_;
    const CacheService& cache_;
    const RateLimiter& rate_limiter_;
};