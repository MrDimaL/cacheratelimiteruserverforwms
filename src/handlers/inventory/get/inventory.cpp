#include "inventory.hpp"

#include <userver/formats/json/value_builder.hpp>
#include <userver/formats/json/serialize.hpp>
#include <userver/storages/postgres/component.hpp>
#include <userver/components/component_context.hpp>

#include <chrono>

InventoryHandler::InventoryHandler(
    const userver::components::ComponentConfig& config,
    const userver::components::ComponentContext& context)
    : userver::server::handlers::HttpHandlerJsonBase(config, context),
      cache_(context.FindComponent<CacheService>()) {

    pg_cluster_ =
        context.FindComponent<userver::components::Postgres>("postgres-db")
            .GetCluster();
}

userver::formats::json::Value InventoryHandler::HandleRequestJsonThrow(
    const userver::server::http::HttpRequest& request,
    const userver::formats::json::Value&,
    userver::server::request::RequestContext&) const {

    const std::string cache_key = "wms:inventory:list:v1";

    if (auto cached = cache_.Get(cache_key)) {
        request.GetHttpResponse().SetHeader(std::string{"X-Cache"}, std::string{"HIT"});
        return userver::formats::json::FromString(*cached);
    }

    auto result = pg_cluster_->Execute(
        userver::storages::postgres::ClusterHostType::kSlave,
        "SELECT p.id, p.name, p.sku, i.quantity, i.last_updated "
        "FROM inventory i JOIN products p ON i.product_id = p.id "
        "ORDER BY p.id");

    userver::formats::json::ValueBuilder items;

    for (const auto& row : result) {
        userver::formats::json::ValueBuilder item;
        item["product_id"] = row["id"].As<int>();
        item["product_name"] = row["name"].As<std::string>();
        item["sku"] = row["sku"].As<std::string>();
        item["quantity"] = row["quantity"].As<int>();
        item["last_updated"] = row["last_updated"].As<std::string>();
        items.PushBack(std::move(item));
    }

    auto response = items.ExtractValue();
    cache_.Set(cache_key, userver::formats::json::ToString(response), std::chrono::seconds{30});
    request.GetHttpResponse().SetHeader(std::string{"X-Cache"}, std::string{"MISS"});
    return response;
}
