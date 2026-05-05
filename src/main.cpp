#include <userver/components/component_list.hpp>
#include <userver/components/minimal_server_component_list.hpp>
#include <userver/utils/daemon_run.hpp>
#include <userver/testsuite/testsuite_support.hpp>
#include <userver/clients/dns/component.hpp>

#include <userver/storages/postgres/component.hpp>
#include <userver/storages/mongo/component.hpp>
#include <userver/storages/redis/component.hpp>
#include <userver/storages/secdist/component.hpp>
#include <userver/storages/secdist/provider_component.hpp>

#include <handlers/auth/post/auth.hpp>
#include <handlers/arrivals/post/arrivals.hpp>
#include <handlers/arrivals/get/arrivals.hpp>
#include <handlers/inventory/post/inventory.hpp>
#include <handlers/inventory/get/inventory.hpp>
#include <handlers/products/post/products.hpp>
#include <handlers/products/get/products.hpp>
#include <handlers/products/delete/products.hpp>
#include <handlers/products/patch/products.hpp>
#include <handlers/users/get/users.hpp>
#include <components/cache/cache_service.hpp>
#include <components/rate_limiter/rate_limiter.hpp>

int main(int argc, char* argv[]) {
    auto component_list =
        userver::components::MinimalServerComponentList()
            .Append<userver::components::TestsuiteSupport>()
            .Append<userver::clients::dns::Component>()
            .Append<userver::components::DefaultSecdistProvider>()
            .Append<userver::components::Secdist>()
            .Append<userver::components::Redis>("redis-cache")
            .Append<CacheService>()
            .Append<RateLimiter>()
            .Append<userver::components::Postgres>("postgres-db")
            .Append<userver::components::Mongo>("mongo-db")
            .Append<AuthHandler>()
            .Append<ProductsHandler>()
            .Append<ProductsCreateHandler>()
            .Append<ProductsUpdateHandler>()
            .Append<ProductsDeleteHandler>()
            .Append<InventoryHandler>()
            .Append<InventoryWriteoffHandler>()
            .Append<UserHandler>()
            .Append<ArrivalsHandlerGet>()
            .Append<ArrivalsHandlerPost>();

    return userver::utils::DaemonMain(argc, argv, component_list);
}
