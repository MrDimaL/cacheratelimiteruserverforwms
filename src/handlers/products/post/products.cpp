#include "products.hpp"

#include <userver/components/component_context.hpp>
#include <userver/server/http/http_status.hpp>
#include <userver/server/handlers/exceptions.hpp>
#include <userver/formats/json/value_builder.hpp>

#include <chrono>
#include <string>
#include <userver/storages/postgres/component.hpp>

ProductsCreateHandler::ProductsCreateHandler(
    const userver::components::ComponentConfig& config,
    const userver::components::ComponentContext& context)
    : userver::server::handlers::HttpHandlerJsonBase(config, context),
      cache_(context.FindComponent<CacheService>()),
      rate_limiter_(context.FindComponent<RateLimiter>()) {

    pg_cluster_ =
        context.FindComponent<userver::components::Postgres>("postgres-db")
            .GetCluster();
}

userver::formats::json::Value ProductsCreateHandler::HandleRequestJsonThrow(
    const userver::server::http::HttpRequest& request,
    const userver::formats::json::Value& request_json,
    userver::server::request::RequestContext&) const {


    const auto forwarded_for = request.GetHeader("X-Forwarded-For");
    const auto real_ip = request.GetHeader("X-Real-IP");
    const std::string client_id = !forwarded_for.empty() ? forwarded_for : (!real_ip.empty() ? real_ip : "local");

    const auto rate = rate_limiter_.Check(
        "wms:rate:products:create:" + client_id,
        30,
        std::chrono::seconds{60});

    request.GetHttpResponse().SetHeader(std::string{"X-RateLimit-Limit"}, std::to_string(rate.limit));
    request.GetHttpResponse().SetHeader(std::string{"X-RateLimit-Remaining"}, std::to_string(rate.remaining));
    request.GetHttpResponse().SetHeader(std::string{"X-RateLimit-Reset"}, std::to_string(rate.reset_after_seconds));

    if (!rate.allowed) {
        request.SetResponseStatus(userver::server::http::HttpStatus::kTooManyRequests);
        userver::formats::json::ValueBuilder limited;
        limited["error"] = "rate limit exceeded";
        limited["limit"] = rate.limit;
        limited["reset_after_seconds"] = rate.reset_after_seconds;
        return limited.ExtractValue();
    }

    const auto& body = request_json;

    if (!body.HasMember("name") || !body.HasMember("sku") || !body.HasMember("price")) {
        throw userver::server::handlers::ClientError(
            userver::server::handlers::ExternalBody{"Missing required fields"});
    }

    auto name = body["name"].As<std::string>();
    auto sku = body["sku"].As<std::string>();
    auto price = body["price"].As<double>();

    auto result = pg_cluster_->Execute(
        userver::storages::postgres::ClusterHostType::kMaster,
        "INSERT INTO products (name, sku, price) VALUES ($1, $2, $3) RETURNING id",
        name, sku, price);

    int new_id = result[0][0].As<int>();

    pg_cluster_->Execute(
        userver::storages::postgres::ClusterHostType::kMaster,
        "INSERT INTO inventory (product_id, quantity) VALUES ($1, 0)",
        new_id);

    cache_.Delete("wms:products:list:v1");
    cache_.Delete("wms:inventory:list:v1");

    userver::formats::json::ValueBuilder response;
    response["id"] = new_id;
    response["status"] = "created";

    return response.ExtractValue();
}
