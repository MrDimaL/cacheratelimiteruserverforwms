db.createCollection("writeoffs", {
  validator: {
    $jsonSchema: {
      bsonType: "object",
      required: ["product_id", "quantity", "created_at"],
      properties: {
        product_id: {
          bsonType: "int",
          description: "ID продукта обязателен"
        },
        quantity: {
          bsonType: "int",
          minimum: 1,
          description: "Количество должно быть > 0"
        },
        reason: {
          bsonType: "string",
          description: "Причина списания"
        },
        created_at: {
          bsonType: "string",
          description: "Дата создания"
        }
      }
    }
  }
})