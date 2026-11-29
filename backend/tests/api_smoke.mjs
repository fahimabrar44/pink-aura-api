const base = process.env.API_BASE_URL ?? "http://127.0.0.1:8080/api/v1";
const stamp = Date.now();
const email = `api-smoke-${stamp}@example.com`;
const phone = `017${String(stamp).slice(-8)}`;
const password = "CrossCart#12345";

let cookies = "";
let accessToken = "";
let userId = "";
let variantId = "";
let productId = "";
let productSlug = "";
let addressId = "";

function cookieHeader() {
  return cookies;
}

function storeCookies(response) {
  const setCookies =
    typeof response.headers.getSetCookie === "function"
      ? response.headers.getSetCookie()
      : [];

  if (setCookies.length === 0) return;

  const jar = new Map(
    cookies
      .split(";")
      .map((part) => part.trim())
      .filter(Boolean)
      .map((part) => {
        const [name, ...rest] = part.split("=");
        return [name, rest.join("=")];
      }),
  );

  for (const value of setCookies) {
    const [pair] = value.split(";");
    const [name, ...rest] = pair.split("=");
    const cookieName = name.trim();
    const cookieValue = rest.join("=");

    if (cookieValue === "") {
      jar.delete(cookieName);
    } else {
      jar.set(cookieName, cookieValue);
    }
  }

  cookies = [...jar.entries()].map(([name, value]) => `${name}=${value}`).join("; ");
}

let passed = 0;
function check(condition, label, detail) {
  if (!condition) {
    throw new Error(`FAIL ${label}${detail ? `: ${detail}` : ""}`);
  }
  passed += 1;
  console.log(`✔ ${label}`);
}

async function request(path, { method = "GET", body, token, extraHeaders = {} } = {}) {
  const headers = {
    Accept: "application/json",
    ...extraHeaders,
  };

  if (body !== undefined) headers["Content-Type"] = "application/json";
  if (token) headers.Authorization = `Bearer ${token}`;
  if (cookies) headers.Cookie = cookieHeader();

  const response = await fetch(`${base}${path}`, {
    method,
    headers,
    body: body === undefined ? undefined : JSON.stringify(body),
  });

  storeCookies(response);

  const text = await response.text();
  let data = null;

  try {
    data = text ? JSON.parse(text) : null;
  } catch {
    data = text;
  }

  return { response, data, text };
}

async function main() {
  {
    const { response, data } = await request("/health");
    check(response.status === 200 && data?.status === "ok", "health");
  }

  {
    const { response, data } = await request("/ready");
    check(response.status === 200 && data?.database === "up", "ready (database up)");
  }

  {
    const { response, data } = await request("/meta");
    check(response.status === 200 && data?.currency === "BDT", "meta");
  }

  {
    const { response, data } = await request(
      "/categories",
    );
    check(response.status === 200, "categories 200");
    check(Array.isArray(data?.categories), "categories array");
    check(data.categories.length === 4, "4 seeded categories", String(data.categories?.length));
  }

  {
    const { response, data } = await request("/products?limit=50");
    check(response.status === 200, "products 200");
    check(Array.isArray(data?.products), "products array");
    check(data.products.length === 10, "10 seeded products", String(data.products?.length));
    check(data.total === 10, "product total 10");

    const detail = await request(`/products/${data.products[0].slug}`);
    check(detail.response.status === 200 && detail.data?.product?.slug === data.products[0].slug, "product detail");
    productId = detail.data.product.id;
    productSlug = detail.data.product.slug;
    variantId = detail.data.product.variants?.[0]?.id ?? "";
    check(typeof productId === "string" && typeof variantId === "string", "product identifiers");
  }

  {
    const { response, data } = await request("/content/pages/shipping");
    check(response.status === 200 && data?.page?.slug === "shipping", "content page shipping");
    check(typeof data.page.body_md === "string" && data.page.body_md.length > 20, "content page body");

    const missing = await request("/content/pages/not-a-real-page");
    check(missing.response.status === 404, "missing content page 404");

    const faqs = await request("/content/faqs");
    check(faqs.response.status === 200 && Array.isArray(faqs.data?.faqs), "faqs 200");
    check(faqs.data.faqs.length >= 6, "seeded faqs", String(faqs.data.faqs?.length));

    const banners = await request("/content/banners?placement=home");
    check(banners.response.status === 200 && Array.isArray(banners.data?.banners), "banners 200");
    check(banners.data.banners.length >= 1, "seeded banners", String(banners.data.banners?.length));
  }

  {
    const { response, data } = await request("/categories/skincare");
    check(response.status === 200, "category detail 200");
    check(data?.category?.slug === "skincare", "category detail slug");
    check(Array.isArray(data?.products) && data.products.length >= 1, "category products");
  }

  {
    const { response, data } = await request("/auth/register", {
      method: "POST",
      body: { full_name: "API Smoke", email, phone, password },
    });
    check(response.status === 201, "register 201", `${response.status} ${JSON.stringify(data)}`);
    check(typeof data?.access_token === "string" && data.access_token.length > 20, "register access token");
    check(data?.user?.email === email, "register user email");
    check(data?.user?.phone === `+880${phone.slice(1)}`, "register phone normalized");
    check(cookies.includes("cc_refresh="), "refresh cookie set");
    check(cookies.includes("cc_session="), "session hint cookie set");
    accessToken = data.access_token;
    userId = data.user.id;
  }

  {
    const { response } = await request("/auth/register", {
      method: "POST",
      body: { full_name: "API Smoke", email, password },
    });
    check(response.status === 409, "duplicate email 409", String(response.status));
  }

  {
    const { response, data } = await request("/auth/me", { token: accessToken });
    check(response.status === 200 && data?.user?.id === userId, "auth/me");
  }

  {
    const { response, data } = await request("/auth/me", { token: "not-a-token" });
    check(response.status === 401 && data?.error?.code === "INVALID_TOKEN", "invalid token 401");
  }

  {
    const { response, data } = await request("/account/profile", {
      method: "PATCH",
      token: accessToken,
      body: { full_name: "API Smoke Updated" },
    });
    check(response.status === 200 && data?.user?.full_name === "API Smoke Updated", "profile update");
  }

  {
    const { response, data } = await request("/account/addresses", {
      method: "POST",
      token: accessToken,
      body: {
        label: "Home",
        recipient: "API Smoke Updated",
        phone,
        division: "Dhaka",
        district: "Dhaka",
        thana: "Dhanmondi",
        address_line: "House 12, Road 5",
        postcode: "1205",
        is_default: true,
      },
    });
    check(response.status === 201 && data?.address?.is_default === true, "create address");
    addressId = data.address.id;
  }

  {
    const { response, data } = await request("/account/addresses", {
      token: accessToken,
    });
    check(response.status === 200 && data?.addresses?.length === 1, "list addresses");
  }

  {
    const { response, data } = await request("/account/orders", {
      token: accessToken,
    });
    check(response.status === 200 && Array.isArray(data?.orders), "list orders");
    check(data.orders.length === 0, "orders empty for new account");
  }

  {
    const { response } = await request("/account/orders/00000000-0000-4000-8000-000000000001", {
      token: accessToken,
    });
    check(response.status === 404, "unknown order 404");
  }

  {
    const guestCart = await request("/cart");
    check(guestCart.response.status === 200 && guestCart.data?.cart?.id, "guest cart created");
    check(cookies.includes("cc_cart="), "guest cart cookie set");

    const add = await request("/cart/items", {
      method: "POST",
      body: { variant_id: variantId, quantity: 1 },
    });
    check(add.response.status === 200, "guest cart add", `${add.response.status} ${JSON.stringify(add.data)}`);
    check(add.data?.cart?.items?.length === 1, "guest cart item present");

    const itemId = add.data.cart.items[0].id;
    const patch = await request(`/cart/items/${itemId}`, {
      method: "PATCH",
      body: { quantity: 2 },
    });
    check(patch.response.status === 200 && patch.data?.cart?.items?.[0]?.quantity === 2, "cart quantity update");

    const merge = await request("/cart/merge", { method: "POST", token: accessToken });
    check(merge.response.status === 200, "cart merge", `${merge.response.status} ${JSON.stringify(merge.data)}`);
    check(merge.data?.cart?.items?.length === 1, "merged cart item present");
    check(!cookies.includes("cc_cart="), "guest cart cookie cleared after merge");

    const mergedItemId = merge.data.cart.items[0].id;
    const badQty = await request(`/cart/items/${mergedItemId}`, {
      method: "PATCH",
      body: { quantity: 0 },
    });
    check(badQty.response.status === 400, "cart quantity validated");
  }

  {
    const validation = await request("/checkout/validate", {
      method: "POST",
      token: accessToken,
      body: {
        address_id: addressId,
        payment_method: "cod",
        coupon_code: "WELCOME10",
      },
    });
    check(validation.response.status === 200, "checkout validate 200");
    check(Array.isArray(validation.data?.issues) && validation.data.issues.length === 0, "checkout no issues");
    check(validation.data?.cart?.items?.length === 1, "checkout cart present");
    check(validation.data.discount > 0, "checkout coupon discount", String(validation.data?.discount));
    check(
      validation.data.total ===
        validation.data.cart.subtotal - validation.data.discount + validation.data.shipping_fee,
      "checkout total arithmetic",
    );
  }

  let orderId = "";
  let orderNumber = "";

  {
    const idempotencyKey = `smoke-order-${stamp}`;
    const { response, data } = await request("/orders", {
      method: "POST",
      token: accessToken,
      extraHeaders: { "Idempotency-Key": idempotencyKey },
      body: {
        address_id: addressId,
        payment_method: "cod",
        coupon_code: "WELCOME10",
        customer_note: "Smoke test order",
      },
    });
    check(response.status === 201, "COD order created", `${response.status} ${JSON.stringify(data)}`);
    check(/^CC-\d{6}-\d{4,}$/.test(data?.order?.order_number ?? ""), "order number format");
    check(data.order.status === "pending" && data.order.payment_provider === "cod", "order pending COD");
    check(data.order.items?.length === 1 && data.order.payments?.length === 1, "order items and payment");
    orderId = data.order.id;
    orderNumber = data.order.order_number;

    const replay = await request("/orders", {
      method: "POST",
      token: accessToken,
      extraHeaders: { "Idempotency-Key": idempotencyKey },
      body: {
        address_id: addressId,
        payment_method: "cod",
        coupon_code: "WELCOME10",
      },
    });
    check(replay.response.status === 200, "idempotent order replay 200");
    check(replay.data?.order?.id === orderId && replay.data.order.order_number === orderNumber, "idempotent replay same order");
  }

  {
    const lookup = await request(`/orders/${orderId}`, { token: accessToken });
    check(lookup.response.status === 200 && lookup.data?.order?.id === orderId, "order lookup by owner");

    const trackPhone = await request("/orders/track", {
      method: "POST",
      body: { order_number: orderNumber, contact: phone },
    });
    check(trackPhone.response.status === 200 && trackPhone.data?.order?.id === orderId, "public order track by phone");

    const trackEmail = await request("/orders/track", {
      method: "POST",
      body: { order_number: orderNumber.toLowerCase(), contact: email },
    });
    check(trackEmail.response.status === 200 && trackEmail.data?.order?.id === orderId, "public order track by email");

    const trackWrong = await request("/orders/track", {
      method: "POST",
      body: { order_number: orderNumber, contact: "01700000000" },
    });
    check(trackWrong.response.status === 404, "public order track rejects wrong contact");

    const cancel = await request(`/orders/${orderId}/cancel`, {
      method: "POST",
      token: accessToken,
    });
    check(cancel.response.status === 200 && cancel.data?.order?.status === "cancelled", "order cancel");

    const afterCancel = await request(`/orders/${orderId}`, { token: accessToken });
    check(afterCancel.response.status === 200 && afterCancel.data?.order?.status === "cancelled", "cancelled order persisted");

    const empty = await request("/checkout/validate", {
      method: "POST",
      token: accessToken,
      body: { address_id: addressId, payment_method: "cod" },
    });
    check(empty.response.status === 200 && empty.data?.issues?.some((issue) => issue.code === "CART_EMPTY"), "empty cart validation issue");
  }

  {
    const add = await request(`/wishlist/${productId}`, { method: "POST", token: accessToken });
    check(add.response.status === 201, "wishlist add");

    const list = await request("/wishlist", { token: accessToken });
    check(list.response.status === 200 && list.data?.products?.length === 1, "wishlist list");

    const remove = await request(`/wishlist/${productId}`, { method: "DELETE", token: accessToken });
    check(remove.response.status === 204, "wishlist remove");
  }

  {
    const reviews = await request(`/products/${productSlug}/reviews`);
    check(reviews.response.status === 200 && Array.isArray(reviews.data?.reviews), "reviews list");

    const ineligible = await request(`/products/${productSlug}/reviews`, {
      method: "POST",
      token: accessToken,
      body: { rating: 5, title: "Smoke review", body: "This review should need a delivered order." },
    });
    check(ineligible.response.status === 403 && ineligible.data?.error?.code === "REVIEW_NOT_ELIGIBLE", "review requires delivered order");
  }

  {
    const methods = await request("/payments/methods");
    check(methods.response.status === 200 && Array.isArray(methods.data?.methods), "payment methods 200");
    const cod = methods.data.methods.find((method) => method.id === "cod");
    const bkash = methods.data.methods.find((method) => method.id === "bkash");
    check(cod?.enabled === true && bkash?.enabled === false, "COD live, bKash disabled");

    const forbidden = await request("/admin/dashboard", { token: accessToken });
    check(forbidden.response.status === 403, "admin dashboard forbidden for customer");
  }

  {
    const { response, data } = await request("/newsletter", {
      method: "POST",
      body: { email: `newsletter-${stamp}@example.com`, locale: "bn" },
    });
    check(response.status === 201 && data?.subscribed === true, "newsletter subscribe");
  }

  {
    const { response, data } = await request("/contact", {
      method: "POST",
      body: {
        name: "API Smoke",
        email,
        phone,
        subject: "API verification",
        message: "This is an automated backend smoke test for Cross Cart.",
      },
    });
    check(response.status === 201 && typeof data?.message === "string", "contact submit");
  }

  {
    const { response } = await request("/auth/login", {
      method: "POST",
      body: { identifier: phone, password },
    });
    check(response.status === 200, "login by phone");
    const me = await request("/auth/me", { token: accessToken });
    check(me.response.status === 200, "phone login access token");
  }

  {
    const { response } = await request("/auth/login", {
      method: "POST",
      body: { identifier: email, password },
    });
    check(response.status === 200, "login by email");
  }

  {
    const oldCookies = cookies;
    cookies = oldCookies;
    const refresh = await request("/auth/refresh", { method: "POST" });
    check(refresh.response.status === 200 && refresh.data?.access_token, "refresh token rotation");
    accessToken = refresh.data.access_token;
    const me = await request("/auth/me", { token: accessToken });
    check(me.response.status === 200, "new access token valid");
  }

  {
    const resend = await request("/auth/resend-verification", {
      method: "POST",
      token: accessToken,
    });
    check(resend.response.status === 200, "resend verification 200");
    if (typeof resend.data?.debug_token === "string") {
      const verify = await request("/auth/verify-email", {
        method: "POST",
        body: { token: resend.data.debug_token },
      });
      check(verify.response.status === 200, "verify email");
      const me = await request("/auth/me", { token: accessToken });
      check(typeof me.data?.user?.email_verified_at === "string", "email verified timestamp");
    }
  }

  {
    const options = await request("/products", {
      method: "OPTIONS",
      extraHeaders: {
        Origin: "http://localhost:3000",
        "Access-Control-Request-Method": "GET",
      },
    });
    check(
      options.response.status === 204 || options.response.status === 200,
      "CORS preflight answered",
      String(options.response.status),
    );
  }

  {
    const { response, data } = await request("/auth/logout", {
      method: "POST",
      token: accessToken,
    });
    check(response.status === 204, "logout 204", String(response.status));
    const oldCookies = cookies;
    cookies = oldCookies;
    const refresh = await request("/auth/refresh", { method: "POST" });
    check(refresh.response.status === 401, "refresh after logout rejected", String(refresh.response.status));
  }

  {
    const recoveryEmail = `api-recovery-${stamp}@example.com`;
    const recoveryPhone = `018${String(stamp).slice(-8)}`;
    const recoveryPassword = "Recovery#12345";
    const newPassword = "Recovery#67890";

    const registered = await request("/auth/register", {
      method: "POST",
      body: {
        full_name: "API Recovery",
        email: recoveryEmail,
        phone: recoveryPhone,
        password: recoveryPassword,
      },
    });
    check(registered.response.status === 201, "recovery account registered");

    const forgot = await request("/auth/forgot-password", {
      method: "POST",
      body: { identifier: recoveryEmail },
    });
    check(forgot.response.status === 200 && typeof forgot.data?.message === "string", "forgot password generic 200");

    const unknown = await request("/auth/forgot-password", {
      method: "POST",
      body: { identifier: `missing-${stamp}@example.com` },
    });
    check(unknown.response.status === 200 && unknown.data?.debug_token === undefined, "forgot password hides unknown account");

    if (typeof forgot.data?.debug_token === "string") {
      const reset = await request("/auth/reset-password", {
        method: "POST",
        body: { token: forgot.data.debug_token, new_password: newPassword },
      });
      check(reset.response.status === 200, "reset password");

      const oldLogin = await request("/auth/login", {
        method: "POST",
        body: { identifier: recoveryEmail, password: recoveryPassword },
      });
      check(oldLogin.response.status === 401, "old password rejected after reset");

      const newLogin = await request("/auth/login", {
        method: "POST",
        body: { identifier: recoveryEmail, password: newPassword },
      });
      check(newLogin.response.status === 200 && typeof newLogin.data?.access_token === "string", "login with new password");

      const reused = await request("/auth/reset-password", {
        method: "POST",
        body: { token: forgot.data.debug_token, new_password: "Another#12345" },
      });
      check(reused.response.status === 400, "reset token single use");
    }
  }

  console.log(`\nAll ${passed} API checks passed.`);
}

main().catch((error) => {
  console.error(error.message);
  process.exit(1);
});
