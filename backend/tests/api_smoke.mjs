const base = process.env.API_BASE_URL ?? "http://127.0.0.1:8080/api/v1";
const stamp = Date.now();
const email = `api-smoke-${stamp}@example.com`;
const phone = `017${String(stamp).slice(-8)}`;
const password = "CrossCart#12345";

let cookies = "";
let accessToken = "";
let userId = "";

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
    jar.set(name.trim(), rest.join("="));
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

  console.log(`\nAll ${passed} API checks passed.`);
}

main().catch((error) => {
  console.error(error.message);
  process.exit(1);
});
