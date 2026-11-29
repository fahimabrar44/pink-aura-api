/**
 * Extended admin control smoke test.
 *
 * Runs against the real C API + PostgreSQL. It exercises the full store-control
 * surface added for the admin panel:
 *   order detail, product CRUD, variants, inventory, customer profile/email,
 *   review filters, storefront settings, offers, pages and FAQs.
 *
 * Required:
 *   ADMIN_EMAIL, ADMIN_PASSWORD
 *
 * Optional:
 *   API_BASE_URL (default http://127.0.0.1:8080/api/v1)
 */

const base = process.env.API_BASE_URL ?? "http://127.0.0.1:8080/api/v1";
const email = process.env.ADMIN_EMAIL;
const password = process.env.ADMIN_PASSWORD;

if (!email || !password) {
  console.error("ADMIN_EMAIL and ADMIN_PASSWORD are required");
  process.exit(1);
}

const stamp = Date.now();
let cookies = "";
let token = "";
let passed = 0;

function storeCookies(response) {
  const values =
    typeof response.headers.getSetCookie === "function"
      ? response.headers.getSetCookie()
      : [];
  if (!values.length) return;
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
  for (const value of values) {
    const [pair] = value.split(";");
    const [name, ...rest] = pair.split("=");
    jar.set(name.trim(), rest.join("="));
  }
  cookies = [...jar.entries()].map(([name, value]) => `${name}=${value}`).join("; ");
}

function check(condition, label, detail = "") {
  if (!condition) {
    throw new Error(`FAIL ${label}${detail ? `: ${detail}` : ""}`);
  }
  passed += 1;
  console.log(`✔ ${label}`);
}

async function req(path, { method = "GET", body } = {}) {
  const headers = { Accept: "application/json" };
  if (body !== undefined) headers["Content-Type"] = "application/json";
  if (token) headers.Authorization = `Bearer ${token}`;
  if (cookies) headers.Cookie = cookies;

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
  return { response, data };
}

async function main() {
  const login = await req("/auth/login", {
    method: "POST",
    body: { identifier: email, password },
  });
  check(
    login.response.status === 200 &&
      ["admin", "super_admin"].includes(login.data.user?.role),
    "admin login",
    `${login.response.status} ${JSON.stringify(login.data)}`,
  );
  token = login.data.access_token;

  const categories = await req("/categories");
  check(categories.response.status === 200, "categories loaded");
  const categoryId = categories.data.categories?.[0]?.id;
  check(Boolean(categoryId), "category id available");

  const orders = await req("/admin/orders?limit=1");
  check(orders.response.status === 200, "admin order list");
  if (orders.data.orders?.length) {
    const detail = await req(`/admin/orders/${orders.data.orders[0].id}`);
    check(detail.response.status === 200, "admin order detail");
    check(Array.isArray(detail.data.order?.items), "order detail items");
    check(Array.isArray(detail.data.order?.status_history), "order timeline");
  }

  const slug = `admin-smoke-${stamp}`;
  const sku = `SMOKE-${stamp}`.slice(0, 64);
  const create = await req("/admin/products", {
    method: "POST",
    body: {
      category_id: categoryId,
      name_en: "Admin Smoke Product",
      name_bn: "অ্যাডমিন স্মোক পণ্য",
      slug,
      sku_base: sku,
      short_description_en: "Created by admin control smoke",
      short_description_bn: "অ্যাডমিন কন্ট্রোল স্মোক",
      description_en: "A temporary product created by the admin control smoke test.",
      description_bn: "অ্যাডমিন কন্ট্রোল স্মোক টেস্টের জন্য তৈরি অস্থায়ী পণ্য।",
      size_en: "1 unit",
      size_bn: "১ ইউনিট",
      pack_label: "SMOKE",
      status: "active",
      is_featured: false,
      price: 10000,
      compare_at_price: 12000,
      variant_name: "Default",
      variant_sku: sku,
      stock_quantity: 5,
      batch_no: `BATCH-${stamp}`,
      highlights: {
        bn: ["অ্যাডমিন টেস্ট"],
        en: ["Admin test"],
      },
    },
  });
  check(
    create.response.status === 201,
    "product create",
    `${create.response.status} ${JSON.stringify(create.data)}`,
  );
  const productId = create.data.product?.id;
  check(Boolean(productId), "created product id");
  check(create.data.product?.variants?.length === 1, "default variant created");
  check(create.data.product?.batches?.length === 1, "initial stock batch");

  const detail = await req(`/admin/products/${productId}`);
  check(detail.response.status === 200, "product detail");
  check(detail.data.product?.stock_available === 5, "initial stock available");

  const update = await req(`/admin/products/${productId}`, {
    method: "PUT",
    body: {
      name_en: "Admin Smoke Product Updated",
      price: 11000,
      compare_at_price: 12000,
    },
  });
  check(update.response.status === 200, "product full update");
  check(update.data.product?.price === 11000, "updated product price");

  const variant = await req(`/admin/products/${productId}/variants`, {
    method: "POST",
    body: {
      name: "Second variant",
      sku: `${sku}-2`.slice(0, 64),
      price: 12000,
      is_active: true,
    },
  });
  check(variant.response.status === 201, "variant create");
  const variantId = variant.data.variant?.id;

  const variantUpdate = await req(`/admin/variants/${variantId}`, {
    method: "PATCH",
    body: { price: 12500, is_active: false },
  });
  check(variantUpdate.response.status === 200, "variant update");
  check(variantUpdate.data.variant?.price === 12500, "variant price updated");

  const received = await req("/admin/inventory", {
    method: "POST",
    body: {
      variant_id: create.data.product.variants[0].id,
      batch_no: `RECV-${stamp}`,
      quantity: 3,
      expiry_date: "2028-12-31",
    },
  });
  check(received.response.status === 201, "inventory receive");
  const batchId = received.data.batch?.id;

  const adjusted = await req("/admin/inventory/adjust", {
    method: "POST",
    body: {
      batch_id: batchId,
      quantity_delta: -1,
      reason: "Admin smoke adjustment",
    },
  });
  check(adjusted.response.status === 200, "inventory adjust");

  const content = await req("/admin/content");
  check(content.response.status === 200, "admin content load");
  check(Boolean(content.data.settings), "storefront settings present");

  const home = content.data.settings["storefront.home"] ?? {};
  const setting = await req("/admin/content/settings/storefront.home", {
    method: "PUT",
    body: { value: home },
  });
  check(setting.response.status === 200, "storefront home copy update");

  const banner = await req("/admin/banners", {
    method: "POST",
    body: {
      placement: "all",
      title: `Smoke offer ${stamp}`,
      subtitle: "Admin offer smoke",
      link_url: "/shop",
      cta_label: "Shop",
      theme: "gold",
      is_active: true,
      sort_order: 99,
    },
  });
  check(banner.response.status === 201, "offer create");
  const bannerId = banner.data.banner?.id;

  const bannerUpdate = await req(`/admin/banners/${bannerId}`, {
    method: "PATCH",
    body: { subtitle: "Updated offer smoke", is_active: false },
  });
  check(bannerUpdate.response.status === 200, "offer update");
  const bannerDelete = await req(`/admin/banners/${bannerId}`, {
    method: "DELETE",
  });
  check(bannerDelete.response.status === 204, "offer delete");

  const page = await req("/admin/pages", {
    method: "POST",
    body: {
      slug: `smoke-page-${stamp}`,
      title: "Smoke page",
      body_md: "# Smoke page\n\nCreated by the admin control smoke test.",
      is_published: false,
    },
  });
  check(page.response.status === 201, "content page create");
  const pageId = page.data.page?.id;

  const pageUpdate = await req(`/admin/pages/${pageId}`, {
    method: "PATCH",
    body: { title: "Smoke page updated", is_published: true },
  });
  check(pageUpdate.response.status === 200, "content page update");
  const pageDelete = await req(`/admin/pages/${pageId}`, { method: "DELETE" });
  check(pageDelete.response.status === 204, "content page delete");

  const faq = await req("/admin/faqs", {
    method: "POST",
    body: {
      category: "Smoke",
      question: `Smoke FAQ ${stamp}?`,
      answer_md: "Temporary FAQ created by the smoke test.",
      is_active: true,
    },
  });
  check(faq.response.status === 201, "FAQ create");
  const faqId = faq.data.faq?.id;
  const faqUpdate = await req(`/admin/faqs/${faqId}`, {
    method: "PATCH",
    body: { is_active: false },
  });
  check(faqUpdate.response.status === 200, "FAQ update");
  const faqDelete = await req(`/admin/faqs/${faqId}`, { method: "DELETE" });
  check(faqDelete.response.status === 204, "FAQ delete");

  const categorySlug = `smoke-category-${stamp}`;
  const categoryCreate = await req("/admin/categories", {
    method: "POST",
    body: {
      slug: categorySlug,
      name_bn: "স্মোক ক্যাটাগরি",
      name_en: "Smoke Category",
      description_bn: "পরীক্ষামূলক ক্যাটাগরি",
      description_en: "Test category",
      sort_order: 99,
    },
  });
  check(categoryCreate.response.status === 201, "category create");
  const smokeCategoryId = categoryCreate.data.category?.id;
  check(Boolean(smokeCategoryId), "category create id");

  const categoryList = await req("/admin/categories");
  check(categoryList.response.status === 200, "category list");
  check(
    categoryList.data.categories?.some((item) => item.id === smokeCategoryId),
    "category appears in list",
  );

  const categoryUpdate = await req(`/admin/categories/${smokeCategoryId}`, {
    method: "PATCH",
    body: { name_en: "Smoke Category Updated", is_active: false },
  });
  check(categoryUpdate.response.status === 200, "category update");
  check(
    categoryUpdate.data.category?.name_en === "Smoke Category Updated",
    "category name update",
  );
  check(categoryUpdate.data.category?.is_active === false, "category deactivate");

  const categoryDelete = await req(`/admin/categories/${smokeCategoryId}`, {
    method: "DELETE",
  });
  check(categoryDelete.response.status === 204, "category delete");

  const populatedCategory = categoryList.data.categories?.find(
    (item) => item.product_count > 0,
  );
  if (populatedCategory) {
    const blockedDelete = await req(
      `/admin/categories/${populatedCategory.id}`,
      { method: "DELETE" },
    );
    check(blockedDelete.response.status === 409, "category with products blocked");
  }

  const customers = await req("/admin/customers?limit=1");
  check(customers.response.status === 200, "admin customer list");
  if (customers.data.customers?.length) {
    const customerId = customers.data.customers[0].id;
    const customer = await req(`/admin/customers/${customerId}`);
    check(customer.response.status === 200, "customer full profile");
    check(Array.isArray(customer.data.customer?.addresses), "customer addresses");
    check(Array.isArray(customer.data.customer?.orders), "customer orders");
    check(Array.isArray(customer.data.customer?.reviews), "customer reviews");

    const customerUpdate = await req(`/admin/customers/${customerId}`, {
      method: "PATCH",
      body: { full_name: customer.data.customer.full_name },
    });
    check(customerUpdate.response.status === 200, "customer profile update");

    if (customer.data.customer.email) {
      const mail = await req(`/admin/customers/${customerId}/email`, {
        method: "POST",
        body: {
          subject: "Pink Aura Wellness admin smoke",
          body: "This is an admin control smoke test message.",
        },
      });
      check(mail.response.status === 200, "customer email action");
      check(typeof mail.data.email?.queued === "boolean", "email delivery state");
    }
  }

  const reviews = await req("/admin/reviews?status=all&limit=5");
  check(reviews.response.status === 200, "review full list");
  if (reviews.data.reviews?.length) {
    const review = reviews.data.reviews[0];
    const productReviews = await req(
      `/admin/reviews?status=all&product=${encodeURIComponent(review.product_slug)}`,
    );
    check(productReviews.response.status === 200, "review product filter");
  }

  const archived = await req(`/admin/products/${productId}`, {
    method: "DELETE",
  });
  check(archived.response.status === 204, "product archive");

  console.log(`\nAll ${passed} admin control checks passed.`);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
