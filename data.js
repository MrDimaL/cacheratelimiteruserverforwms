db.writeoffs.insertMany([
  {
    product_id: 1,
    quantity: 5,
    reason: "Брак при приемке",
    created_at: "2026-04-01"
  },
  {
    product_id: 2,
    quantity: 3,
    reason: "Повреждение",
    created_at: "2026-04-02"
  },
  {
    product_id: 1,
    quantity: 2,
    reason: "Потеря",
    created_at: "2026-04-03"
  },
  {
    product_id: 3,
    quantity: 7,
    reason: "Списание по сроку",
    created_at: "2026-04-05"
  }
])