# Performance design: кеширование и rate limiting для WMS API

## 1. Анализ производительности

Проект - REST API складской системы на userver. Основные сущности: пользователи, товары, остатки на складе, поступления и списания.

### Hot paths

Чаще всего в системе будут вызываться read endpoints:

- `GET /products` - список товаров;
- `GET /inventory` - текущие остатки на складе;
- `GET /arrivals` - история поступлений;
- `GET /users/{username}` - получение данных пользователя.

Для выполнения домашнего задания кеширование реализовано для двух endpoints:

- `GET /products`;
- `GET /inventory`.

### Потенциально медленные операции

Медленные места в текущем приложении:

- запросы к PostgreSQL;
- JOIN-запросы, например `inventory + products`;
- транзакции при поступлениях и списаниях;
- запись документов списания в MongoDB;
- сериализация больших SQL-результатов в JSON.

### Требования к производительности

Целевые требования для учебного проекта:

- `GET /products` при cache hit: до 50 мс;
- `GET /inventory` при cache hit: до 50 мс;
- `GET` endpoints при cache miss: до 300 мс;
- `POST/PATCH/DELETE` endpoints: до 500 мс;
- защита write endpoints от всплесков запросов с помощью rate limiting.

## 2. Стратегия кеширования

Для проекта выбрана стратегия **Cache-Aside / Lazy Loading**.

Алгоритм:

1. Handler проверяет наличие готового JSON-ответа в Redis.
2. Если ключ найден, API возвращает ответ из Redis и добавляет заголовок `X-Cache: HIT`.
3. Если ключ не найден, API выполняет запрос к PostgreSQL.
4. Результат сериализуется в JSON и сохраняется в Redis с TTL.
5. Ответ возвращается клиенту с заголовком `X-Cache: MISS`.

### Endpoint `GET /products`

Кешируемые данные: список товаров.

Причина кеширования:

- endpoint часто читается;
- список товаров обычно меняется реже, чем читается;
- запрос обращается к PostgreSQL и сериализует список в JSON.

Параметры:

- Redis key: `wms:products:list:v1`;
- TTL: 60 секунд;
- стратегия: Cache-Aside.

Инвалидация:

- `POST /products`;
- `PATCH /products/{id}`;
- `DELETE /products/{id}`.

### Endpoint `GET /inventory`

Кешируемые данные: список остатков на складе.

Причина кеширования:

- endpoint часто используется для просмотра состояния склада;
- запрос выполняет JOIN `inventory` и `products`;
- данные меняются только при создании товара, поступлении, списании или изменении товара.

Параметры:

- Redis key: `wms:inventory:list:v1`;
- TTL: 30 секунд;
- стратегия: Cache-Aside.

Инвалидация:

- `POST /products` - создается товар и начальный остаток;
- `PATCH /products/{id}` - меняется название/SKU товара, которые отображаются в остатках;
- `DELETE /products/{id}` - товар удаляется вместе с остатками;
- `POST /inventory/writeoff` - уменьшается остаток;
- `POST /arrivals` - увеличивается остаток.

## 3. Реализация кеширования

Добавлен компонент `CacheService`:

- файл: `src/components/cache_service.hpp`;
- файл: `src/components/cache_service.cpp`.

Компонент инкапсулирует работу с Redis:

- `Get(key)`;
- `Set(key, value, ttl)`;
- `Delete(key)`.

Redis подключен как компонент userver:

- `userver::components::Redis` в `src/main.cpp`;
- настройки `redis-cache` в `config/config.yaml`;
- сервис `redis` в `docker-compose.yaml`.

## 4. Проектирование rate limiting

Rate limiting нужен прежде всего для write endpoints, потому что они создают нагрузку на PostgreSQL и могут менять состояние системы.

"Кандидаты" для ограничения:

- `POST /products`;
- `PATCH /products/{id}`;
- `DELETE /products/{id}`;
- `POST /inventory/writeoff`;
- `POST /arrivals`;
- `POST /auth`.

Для реализации выбран endpoint:

- `POST /products`.

### Алгоритм

Выбран **Fixed Window Counter**.

Причины выбора:

- простой и понятный алгоритм;
- легко реализуется поверх Redis;
- подходит для учебного проекта;
- счетчик можно хранить с TTL, равным размеру окна.

Ограничение:

- 30 запросов в минуту на клиента.

Идентификатор клиента:

- сначала берется `X-Forwarded-For`;
- если его нет, берется `X-Real-IP`;
- если и его нет, используется `local`.

Redis key:

```text
wms:rate:products:create:{client_id}
```

### Поведение при превышении лимита

При превышении лимита API возвращает:

```text
HTTP 429 Too Many Requests
```

Ответ содержит JSON:

```json
{
  "error": "rate limit exceeded",
  "limit": 30,
  "reset_after_seconds": 42
}
```

Также добавляются HTTP-заголовки:

```text
X-RateLimit-Limit
X-RateLimit-Remaining
X-RateLimit-Reset
```

## 5. Реализация rate limiting

Добавлен компонент `RateLimiter`:

- файл: `src/components/rate_limiter.hpp`;
- файл: `src/components/rate_limiter.cpp`.

Для атомарности используется Lua-скрипт Redis:

1. `INCR` увеличивает счетчик окна;
2. при первом запросе выставляется `EXPIRE`;
3. `TTL` возвращает время до сброса окна.

Rate limiter подключен в `ProductsCreateHandler`.

## 6. Как кеширование и rate limiting улучшают производительность

Кеширование снижает нагрузку на PostgreSQL и уменьшает задержку для частых read-запросов. Вместо повторного выполнения SQL-запросов приложение возвращает уже готовый JSON из Redis.

Rate limiting защищает приложение от резкого роста write-запросов. Это помогает предотвратить перегрузку PostgreSQL, MongoDB и самого userver.

## 7. Метрики для мониторинга

Рекомендуемые метрики:

- RPS по каждому endpoint;
- latency P50/P95/P99;
- количество SQL-запросов;
- среднее время SQL-запросов;
- количество Redis-запросов;
- Redis latency;
- cache hits;
- cache misses;
- cache hit rate;
- количество ответов `429 Too Many Requests`;
- количество ошибок `4xx` и `5xx`.

Формула cache hit rate:

```text
cache_hit_rate = cache_hits / (cache_hits + cache_misses)
```

## 8. Проверка эффективности

### Проверка кеширования `GET /products`

```bash
curl -i http://localhost:8080/products
curl -i http://localhost:8080/products
```

Ожидаемый результат:

- первый запрос: `X-Cache: MISS`;
- второй запрос: `X-Cache: HIT`.

### Проверка кеширования `GET /inventory`

```bash
curl -i http://localhost:8080/inventory
curl -i http://localhost:8080/inventory
```

Ожидаемый результат:

- первый запрос: `X-Cache: MISS`;
- второй запрос: `X-Cache: HIT`.

### Проверка инвалидации

```bash
curl -i http://localhost:8080/products
curl -i -X POST http://localhost:8080/products \
  -H "Content-Type: application/json" \
  -d '{"name":"Тестовый товар","sku":"TEST-001","price":100}'
curl -i http://localhost:8080/products
```

После `POST /products` кеш `GET /products` должен быть удален, поэтому следующий `GET /products` снова вернет `X-Cache: MISS`.

### Проверка rate limiting

```bash
for i in {1..35}; do
  curl -i -X POST http://localhost:8080/products \
    -H "Content-Type: application/json" \
    -d "{\"name\":\"Rate Test $i\",\"sku\":\"RT-$i\",\"price\":100}"
done
```

или

```bash
1..35 | ForEach-Object {
    $sku = "RT-$([guid]::NewGuid().ToString('N').Substring(0, 8))-$_"

$json = @"
{
  "name": "Rate Test $_",
  "sku": "$sku",
  "price": 100
}
"@

    [System.IO.File]::WriteAllText("body.json", $json, [System.Text.UTF8Encoding]::new($false))

    curl.exe -i -s -X POST "http://localhost:8080/products" `
      -H "Content-Type: application/json" `
      --data-binary "@body.json" |
      Select-String "HTTP/1.1|X-RateLimit"
}
```

После превышения 30 запросов в минуту endpoint должен вернуть:

```text
HTTP/1.1 429 Too Many Requests
```
