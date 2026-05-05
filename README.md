# Warehouse Management System API

## Описание задания

В рамках лабораторной работы необходимо было получить практические навыки проектирования систем с учетом производительности, реализации кеширования и rate limiting в существующем приложение.

Основные задачи:
1. Анализ производительности
2. Проектирование стратегии кеширования
3. Реализация кеширования
4. Проектирование rate limiting
5. Реализация rate limiting
6. Анализ производительности

[Скачать файл с исходным заданием](system_design_task_05.pdf)

---

## Стек

- C++
- userver
- PostgreSQL
- MongoDB
- Redis
- Docker Compose

## Endpoints

| Метод | Endpoint | Описание |
|---|---|---|
| `POST` | `/auth` | Демо-авторизация |
| `GET` | `/products` | Получить список товаров |
| `POST` | `/products` | Создать товар |
| `PATCH` | `/products/{id}` | Обновить товар |
| `DELETE` | `/products/{id}` | Удалить товар |
| `GET` | `/inventory` | Получить складские остатки |
| `POST` | `/inventory/writeoff` | Списать товар со склада |
| `GET` | `/users/{username}` | Получить пользователя |
| `GET` | `/arrivals` | Получить поступления |
| `POST` | `/arrivals` | Создать поступление |

## Реализованные оптимизации

В рамках домашнего задания добавлены:

1. Кеширование через Redis.
2. Инвалидация кеша при изменении данных.
3. Rate limiting для write endpoint.
4. Документация стратегии производительности в [performance_design.md](performance_design.md).

## Кеширование

Кеширование реализовано для двух endpoints:

- `GET /products`;
- `GET /inventory`.

Используется стратегия **Cache-Aside / Lazy Loading**.

### `GET /products`

- Redis key: `wms:products:list:v1`;
- TTL: 60 секунд;
- заголовки ответа: `X-Cache: HIT` или `X-Cache: MISS`.

Кеш инвалидируется при:

- `POST /products`;
- `PATCH /products/{id}`;
- `DELETE /products/{id}`.

### `GET /inventory`

- Redis key: `wms:inventory:list:v1`;
- TTL: 30 секунд;
- заголовки ответа: `X-Cache: HIT` или `X-Cache: MISS`.

Кеш инвалидируется при:

- `POST /products`;
- `PATCH /products/{id}`;
- `DELETE /products/{id}`;
- `POST /inventory/writeoff`;
- `POST /arrivals`.

## Rate limiting

Rate limiting реализован для:

- `POST /products`.

Алгоритм:

- Fixed Window Counter.

Лимит:

- 30 запросов в минуту на клиента.

При превышении лимита API возвращает:

```text
429 Too Many Requests
```

Заголовки ответа:

```text
X-RateLimit-Limit
X-RateLimit-Remaining
X-RateLimit-Reset
```

## Запуск

```bash
docker compose up --build
```

API будет доступен на:

```text
http://localhost:8080
```

## Проверка кеширования

```bash
curl -i http://localhost:8080/products
curl -i http://localhost:8080/products
```

Первый запрос должен вернуть:

```text
X-Cache: MISS
```

Повторный запрос должен вернуть:

```text
X-Cache: HIT
```

Проверка второго кешируемого endpoint:

```bash
curl -i http://localhost:8080/inventory
curl -i http://localhost:8080/inventory
```

## Проверка инвалидации кеша

```bash
curl -i http://localhost:8080/products

curl -i -X POST http://localhost:8080/products \
  -H "Content-Type: application/json" \
  -d '{"name":"Тестовый товар","sku":"TEST-001","price":100}'

curl -i http://localhost:8080/products
```

После создания товара кеш списка товаров удаляется, поэтому следующий `GET /products` снова должен вернуть `X-Cache: MISS`.

## Проверка rate limiting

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

После 30 запросов в течение минуты должен появиться ответ:

```text
HTTP/1.1 429 Too Many Requests
```

---

## Структура проекта
```txt
cacheratelimiteruserverforwms/
├── config/
│   └── config.yaml
├── sql/
│   ├── 01_schema.sql
│   ├── 02_data.sql
│   └── 03_queries.sql
├── src
│   ├── components
│   │   ├── cache
│   │   │   ├── cache_service.cpp
│   │   │   └── cache_service.hpp
│   │   └── rate_limiter
│   │       ├── rate_limiter.cpp
│   │       └── rate_limiter.hpp
│   ├── handlers
│   │   ├── arrivals/
│   │   │   ├── get/
│   │   │   │   ├── arrivals.cpp
│   │   │   │   └── arrivals.hpp
│   │   │   └── post/
│   │   │       ├── arrivals.cpp
│   │   │       └── arrivals.hpp
│   │   ├── auth/
│   │   │   └── post/
│   │   │       ├── auth.cpp
│   │   │       └── auth.hpp
│   │   ├── inventory/
│   │   │   ├── get/
│   │   │   │   ├── inventory.cpp
│   │   │   │   └── inventory.hpp
│   │   │   └── post/
│   │   │       ├── inventory.cpp
│   │   │       └── inventory.hpp
│   │   ├── products/
│   │   │   ├── delete/
│   │   │   │   ├── products.cpp
│   │   │   │   └── products.hpp
│   │   │   ├── get/
│   │   │   │   ├── products.cpp
│   │   │   │   └── products.hpp
│   │   │   ├── patch/
│   │   │   │   ├── products.cpp
│   │   │   │   └── products.hpp
│   │   │   └── post/
│   │   │       ├── products.cpp
│   │   │       └── products.hpp
│   │   └── users/
│   │       └── get/
│   │           ├── users.cpp
│   │           └── users.hpp
│   └── main.cpp
├── .dockerignore
├── .gitignore
├── CMakeLists.txt
├── data.js
├── docker-compose.yaml
├── Dockerfile
├── queries.js
├── README.md
├── schema_design.md
├── system_design_task_05.pdf
└── validation.js
```

---

## Дополнительные файлы практической работы

### performance_design.md

Описание стратегии кеширования и rate limiting.