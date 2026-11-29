const base = process.env.API_BASE_URL ?? "http://127.0.0.1:18095/api/v1";
const email = process.env.ADMIN_EMAIL;
const password = process.env.ADMIN_PASSWORD;
if (!email || !password) {
  console.error("ADMIN_EMAIL and ADMIN_PASSWORD are required");
  process.exit(1);
}

let cookies = "";
let token = "";
let passed = 0;

function storeCookies(response) {
  const values = typeof response.headers.getSetCookie === "function" ? response.headers.getSetCookie() : [];
  if (!values.length) return;
  const jar = new Map(
    cookies.split(";").map((p) => p.trim()).filter(Boolean).map((p) => {
      const [n, ...r] = p.split("=");
      return [n, r.join("=")];
    }),
  );
  for (const v of values) {
    const [pair] = v.split(";");
    const [n, ...r] = pair.split("=");
    jar.set(n.trim(), r.join("="));
  }
  cookies = [...jar.entries()].map(([n, v]) => `${n}=${v}`).join("; ");
}

function check(cond, label, detail = "") {
  if (!cond) throw new Error(`FAIL ${label}${detail ? `: ${detail}` : ""}`);
  passed += 1;
  console.log(`✔ ${label}`);
}

async function req(path, { method = "GET", body, idempotency } = {}) {
  const headers = { Accept: "application/json" };
  if (body !== undefined) headers["Content-Type"] = "application/json";
  if (token) headers.Authorization = `Bearer ${token}`;
  if (cookies) headers.Cookie = cookies;
  if (idempotency) headers["Idempotency-Key"] = idempotency;
  const response = await fetch(`${base}${path}`, {
    method,
    headers,
    body: body === undefined ? undefined : JSON.stringify(body),
  });
  storeCookies(response);
  const text = await response.text();
  let data = null;
  try { data = text ? JSON.parse(text) : null; } catch { data = text; }
  return { response, data };
}

async function main() {
  {
    const login = await req("/auth/login", { method: "POST", body: { identifier: email, password } });
    check(login.response.status === 200 && login.data.user.role === "admin", "admin login");
    token = login.data.access_token;
  }

  let variantId;
  {
    const product = await req("/products/vitamin-d3-k2");
    variantId = product.data.product.variants[0].id;
    check(Boolean(variantId), "admin product variant");
  }

  {
    const cart = await req("/cart");
    check(cart.response.status === 200, "admin cart");
    const add = await req("/cart/items", { method: "POST", body: { variant_id: variantId, quantity: 1 } });
    check(add.response.status === 200, "admin cart add", `${add.response.status} ${JSON.stringify(add.data)}`);
  }

  let addressId;
  {
    const addresses = await req("/account/addresses");
    check(addresses.response.status === 200 && addresses.data.addresses.length > 0, "admin address exists");
    addressId = addresses.data.addresses[0].id;
  }

  let orderId;
  {
    const create = await req("/orders", {
      method: "POST",
      idempotency: `admin-flow-${Date.now()}`,
      body: { address_id: addressId, payment_method: "cod" },
    });
    check([200, 201].includes(create.response.status), "admin order create", `${create.response.status} ${JSON.stringify(create.data)}`);
    orderId = create.data.order.id;
    check(create.data.order.status === "pending" || create.data.order.status === "confirmed", "order pending");
  }

  {
    for (const status of ["confirmed", "shipped", "delivered"]) {
      const update = await req(`/admin/orders/${orderId}/status`, {
        method: "PATCH",
        body: { status, note: `Smoke: ${status}` },
      });
      check(update.response.status === 200, `admin status ${status}`, `${update.response.status} ${JSON.stringify(update.data)}`);
      check(update.data.order.status === status, `order is ${status}`);
    }

    const invalid = await req(`/admin/orders/${orderId}/status`, {
      method: "PATCH",
      body: { status: "shipped" },
    });
    check([400, 409, 422].includes(invalid.response.status), "invalid transition rejected", String(invalid.response.status));
  }

  let reviewId;
  {
    const review = await req("/products/vitamin-d3-k2/reviews", {
      method: "POST",
      body: { rating: 5, title: "Delivered order review", body: "Verified purchase review created by the admin flow smoke test." },
    });
    check(review.response.status === 201, "create verified review", `${review.response.status} ${JSON.stringify(review.data)}`);
    reviewId = review.data.review.id;
  }

  {
    const pending = await req("/admin/reviews?status=pending");
    check(pending.response.status === 200, "admin pending reviews");
    check(pending.data.reviews.some((r) => r.id === reviewId), "review is pending");
    const approve = await req(`/admin/reviews/${reviewId}`, {
      method: "PATCH",
      body: { status: "approved", admin_reply: "Thank you for your review." },
    });
    check(approve.response.status === 200, "approve review", `${approve.response.status} ${JSON.stringify(approve.data)}`);
    const publicList = await req("/products/vitamin-d3-k2/reviews");
    check(publicList.data.reviews.some((r) => r.id === reviewId), "approved review public");
  }

  {
    const code = `SMOKE${String(Date.now()).slice(-6)}`;
    const coupon = await req("/admin/coupons", {
      method: "POST",
      body: { code, type: "percent", value: 5, min_order: 50000, is_active: false },
    });
    check(coupon.response.status === 201, "admin coupon create", `${coupon.response.status} ${JSON.stringify(coupon.data)}`);
    const list = await req(`/admin/coupons?q=${code}`);
    check(list.response.status === 200, "admin coupon list");
  }

  console.log(`\nAll ${passed} admin flow checks passed.`);
}

main().catch((error) => {
  console.error(error.message);
  process.exit(1);
});
