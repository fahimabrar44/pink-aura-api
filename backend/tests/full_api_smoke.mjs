const base = process.env.API_BASE_URL ?? "http://127.0.0.1:18095/api/v1";
const stamp = Date.now();
const email = `full-smoke-${stamp}@example.com`;
const phone = `97${String(stamp).slice(-8)}`;
const password = "CrossCart#12345";

let cookies = "";
let accessToken = "";
let userId = "";

function storeCookies(response) {
  const setCookies = typeof response.headers.getSetCookie === "function" ? response.headers.getSetCookie() : [];
  if (setCookies.length === 0) return [];
  const jar = new Map(
    cookies.split(";").map((p) => p.trim()).filter(Boolean).map((p) => {
      const [n, ...r] = p.split("=");
      return [n, r.join("=")];
    }),
  );
  for (const value of setCookies) {
    const [pair] = value.split(";");
    const [name, ...rest] = pair.split("=");
    jar.set(name.trim(), rest.join("="));
  }
  cookies = [...jar.entries()].map(([n, v]) => `${n}=${v}`).join("; ");
  return setCookies;
}

let passed = 0;
function check(cond, label, detail = "") {
  if (!cond) throw new Error(`FAIL ${label}${detail ? `: ${detail}` : ""}`);
  passed += 1;
  console.log(`✔ ${label}`);
}

async function req(path, { method = "GET", body, token, headers = {}, idempotency } = {}) {
  const h = { Accept: "application/json", ...headers };
  if (body !== undefined) h["Content-Type"] = "application/json";
  if (token) h.Authorization = `Bearer ${token}`;
  if (cookies) h.Cookie = cookies;
  if (idempotency) h["Idempotency-Key"] = idempotency;
  const response = await fetch(`${base}${path}`, { method, headers: h, body: body === undefined ? undefined : JSON.stringify(body) });
  const setCookies = storeCookies(response);
  const text = await response.text();
  let data = null;
  try { data = text ? JSON.parse(text) : null; } catch { data = text; }
  return { response, data, setCookies };
}

async function main() {
  {
    const r = await req("/auth/register", { method: "POST", body: { full_name: "Full Smoke", email, phone, password } });
    check(r.response.status === 201, "register", `${r.response.status} ${JSON.stringify(r.data)}`);
    accessToken = r.data.access_token;
    userId = r.data.user.id;
    check(cookies.includes("cc_refresh="), "auth cookies");
  }

  let product;
  let variantId;
  let stockBefore;
  {
    const list = await req("/products?limit=50");
    check(list.response.status === 200 && list.data.products.length === 10, "products seeded");
    const detail = await req("/products/vitamin-d3-k2");
    check(detail.response.status === 200, "product detail");
    product = detail.data.product;
    check(Array.isArray(product.variants) && product.variants.length > 0, "product has variants");
    variantId = product.variants[0].id;
    stockBefore = product.stock_available ?? product.variants[0].stock_available;
    console.log("  product", product.slug, "variant", variantId, "stock", stockBefore);
  }

  {
    const cart = await req("/cart");
    check(cart.response.status === 200 && cart.data.cart, "guest cart created", `${cart.response.status} ${JSON.stringify(cart.data)}`);
    check(cookies.includes("cc_cart="), "cart token cookie");
  }

  {
    const add = await req("/cart/items", { method: "POST", body: { variant_id: variantId, quantity: 2 } });
    check(add.response.status === 200, "cart add", `${add.response.status} ${JSON.stringify(add.data)}`);
    const items = add.data.cart?.items ?? [];
    check(items.length === 1 && items[0].quantity === 2, "cart quantity 2");
    check(add.data.cart.item_count === 2, "cart item_count");
  }

  {
    const merged = await req("/cart/merge", { method: "POST", token: accessToken });
    check(merged.response.status === 200, "cart merge", `${merged.response.status} ${JSON.stringify(merged.data)}`);
    check(merged.data.cart?.item_count === 2, "merged cart count");
  }

  let addressId;
  {
    const address = await req("/account/addresses", {
      method: "POST",
      token: accessToken,
      body: {
        label: "Home",
        recipient: "Full Smoke",
        phone,
        division: "West Bengal",
        district: "Kolkata",
        thana: "Ballygunge",
        address_line: "House 10, Road 4",
        postcode: "1205",
        is_default: true,
      },
    });
    check(address.response.status === 201, "address create", `${address.response.status} ${JSON.stringify(address.data)}`);
    addressId = address.data.address.id;
  }

  {
    const validate = await req("/checkout/validate", {
      method: "POST",
      token: accessToken,
      body: { address_id: addressId, payment_method: "cod", coupon_code: "WELCOME10" },
    });
    check(validate.response.status === 200, "checkout validate", `${validate.response.status} ${JSON.stringify(validate.data)}`);
    console.log("  checkout totals", JSON.stringify(validate.data.totals ?? validate.data));
  }

  let order;
  {
    const idempotency = `full-smoke-${stamp}`;
    const create = await req("/orders", {
      method: "POST",
      token: accessToken,
      idempotency,
      body: { address_id: addressId, payment_method: "cod", coupon_code: "WELCOME10", customer_note: "Smoke test order" },
    });
    check([200, 201].includes(create.response.status), "order create", `${create.response.status} ${JSON.stringify(create.data)}`);
    order = create.data.order;
    check(order.order_number?.startsWith("PA-"), "order number prefix", order.order_number);
    check(order.status === "pending" || order.status === "confirmed", "order status");
    check(order.payment_provider === "cod", "order COD");
    check(order.items?.length === 1 && order.items[0].quantity === 2, "order items");
    check(order.total > 0, "order total");

    const again = await req("/orders", {
      method: "POST",
      token: accessToken,
      idempotency,
      body: { address_id: addressId, payment_method: "cod", coupon_code: "WELCOME10" },
    });
    check(again.response.status === 200 || again.response.status === 201, "idempotent order retry");
    check(again.data.order?.id === order.id, "same order on retry");
  }

  {
    const cart = await req("/cart", { token: accessToken });
    check(cart.response.status === 200 && cart.data.cart.item_count === 0, "cart cleared after order");
  }

  {
    const detail = await req(`/orders/${order.id}`, { token: accessToken });
    check(detail.response.status === 200 && detail.data.order.id === order.id, "order detail");
    check(detail.data.order.items.length === 1, "order detail items");
    check(detail.data.order.status_history.length >= 1, "order history");
  }

  {
    const after = await req("/products/vitamin-d3-k2");
    const stockAfter = after.data.product.stock_available;
    check(typeof stockBefore === "number" && stockAfter === stockBefore - 2, "stock decremented", `${stockBefore} -> ${stockAfter}`);
  }

  {
    const cancel = await req(`/orders/${order.id}/cancel`, { method: "POST", token: accessToken, body: {} });
    check(cancel.response.status === 200, "order cancel", `${cancel.response.status} ${JSON.stringify(cancel.data)}`);
    check(cancel.data.order.status === "cancelled", "order cancelled");
  }

  {
    const after = await req("/products/vitamin-d3-k2");
    check(after.data.product.stock_available === stockBefore, "stock restored after cancel", `${stockBefore} vs ${after.data.product.stock_available}`);
  }

  {
    const add = await req(`/wishlist/${product.id}`, { method: "POST", token: accessToken });
    check([200, 201].includes(add.response.status), "wishlist add", `${add.response.status} ${JSON.stringify(add.data)}`);
    const list = await req("/wishlist", { token: accessToken });
    check(list.response.status === 200 && list.data.products?.some((p) => p.id === product.id), "wishlist list");
    const del = await req(`/wishlist/${product.id}`, { method: "DELETE", token: accessToken });
    check(del.response.status === 204, "wishlist remove");
  }

  {
    const reviews = await req("/products/vitamin-d3-k2/reviews");
    check(reviews.response.status === 200 && Array.isArray(reviews.data.reviews), "reviews list");
  }

  {
    const pages = await req("/content/pages/shipping");
    check(pages.response.status === 200 && pages.data.page?.slug === "shipping", "content page");
    const faqs = await req("/content/faqs");
    check(faqs.response.status === 200 && faqs.data.faqs.length >= 6, "content faqs");
    const banners = await req("/content/banners?placement=home");
    check(banners.response.status === 200 && banners.data.banners.length >= 1, "content banners");
  }

  {
    const admin = await req("/admin/dashboard", { token: accessToken });
    check(admin.response.status === 403, "admin forbidden for customer", String(admin.response.status));
  }

  {
    const forgot = await req("/auth/forgot-password", { method: "POST", body: { identifier: email } });
    check(forgot.response.status === 200, "forgot password");
    check(typeof forgot.data.debug_token === "string" && forgot.data.debug_token.length > 20, "debug reset token");
    const reset = await req("/auth/reset-password", {
      method: "POST",
      body: { token: forgot.data.debug_token, new_password: "CrossCart#67890" },
    });
    check(reset.response.status === 200, "reset password", `${reset.response.status} ${JSON.stringify(reset.data)}`);
    const login = await req("/auth/login", { method: "POST", body: { identifier: email, password: "CrossCart#67890" } });
    check(login.response.status === 200, "login with new password");
    accessToken = login.data.access_token;
  }

  {
    const resend = await req("/auth/resend-verification", { method: "POST", token: accessToken });
    check(resend.response.status === 200, "resend verification");
    const token = resend.data.debug_token;
    if (typeof token === "string") {
      const verify = await req("/auth/verify-email", { method: "POST", body: { token } });
      check(verify.response.status === 200, "verify email");
      const me = await req("/auth/me", { token: accessToken });
      check(Boolean(me.data.user.email_verified_at), "email marked verified");
    }
  }

  console.log(`\nAll ${passed} full API checks passed.`);
  console.log("USER_ID=" + userId);
}

main().catch((error) => {
  console.error(error.message);
  process.exit(1);
});
