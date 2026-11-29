# Pink Aura Wellness E-commerce

Pink Aura Wellness is a wellness and beauty e-commerce platform for Kolkata and India: INR pricing, Bangla/English UI, Cash on Delivery first, and UPI / cards ready behind feature flags.

This repository contains the product requirements and the Phase 0 application scaffold:

- `REQUIREMENTS.md` — full SRS (scope, modules, API, data model, security, delivery plan)
- `backend/` — C23 REST API on CivetWeb, PostgreSQL via libpq, CMake build, Unity tests
- `frontend/` — Next.js App Router + TypeScript + Tailwind CSS + shadcn/ui, bilingual (bn/en)
- `deploy/` — Nginx reverse proxy configuration
- `docker-compose.yml` — Postgres + API + Next.js + Nginx for local/production-like runs

## Status

Phase 0-4 customer experience and admin core are implemented. The storefront is fully navigable in both locales: home, shop, all 10 product pages, category index and category pages, brand story, contact, cart, complete COD checkout, FAQ/shipping/returns/privacy/terms, branded 404, and a customer account area. The account area includes register/login (email **or** phone), profile editing, saved addresses, order history and order detail screens wired to the API.

The C backend now covers the full customer API plus the complete store-control admin API: auth and recovery, catalog, cart, checkout validation, COD order placement with FEFO stock reservation, cancellation/restock, order history, wishlist, verified reviews, content, newsletter/contact, and admin dashboard/order/product/variant/inventory/customer/email/review/coupon/content endpoints. See `backend/openapi.yaml` and the API table below.

The API is built and exercised locally on Windows. The Docker image has not been run in this workspace. The storefront uses the API-backed catalogue/content when `API_INTERNAL_URL` is available and falls back to the curated demo catalogue and built-in bilingual copy otherwise; the cart is local-first, and checkout mirrors it into the C cart API before validating stock, delivery, coupons and placing a COD order. Guest checkout and public order tracking work without an account. Online payment gateways and Cloudinary uploads remain external integrations; email sends through SMTP when configured and is otherwise queued. The complete staff admin panel is implemented at `/[locale]/admin`.

## Storefront routes

| Route | Purpose |
|---|---|
| `/[locale]` | Home |
| `/[locale]/shop` | Searchable, filterable catalogue |
| `/[locale]/product/[slug]` | Product detail (10 demo products) |
| `/[locale]/categories` | All categories |
| `/[locale]/categories/[slug]` | Category landing page with products |
| `/[locale]/about` | Brand story and values |
| `/[locale]/contact` | Contact form and channels |
| `/[locale]/info/[slug]` | FAQ, shipping, returns, privacy, terms |
| `/[locale]/cart` | Local-first cart, synced to the API at checkout |
| `/[locale]/checkout` | Complete COD checkout with saved/new address, coupon, review and order confirmation |
| `/[locale]/track-order` | Public order tracking with order number + phone/email, no sign-in |
| `/[locale]/admin` | Complete staff control room: orders/print, products, categories, variants, inventory, customers, email, reviews, coupons, content/offers/pages/FAQs |
| `/[locale]/auth/login` | Login with email or phone |
| `/[locale]/auth/register` | Register with email or phone |
| `/[locale]/auth/forgot-password` | Password reset guidance and support contact |
| `/[locale]/account` | Account overview |
| `/[locale]/account/orders` | Order history |
| `/[locale]/account/orders/[id]` | Order detail and timeline |
| `/[locale]/account/addresses` | Address book |
| `/[locale]/account/profile` | Profile and contact details |

Locale negotiation uses `/bn` (default) and `/en`.

## Account & auth notes

- One identifier field accepts an email address or an Indian phone number (`9830012345` / `+919830012345`).
- Access tokens live in memory; refresh tokens are HttpOnly cookies rotated by the API.
- A non-HttpOnly `cc_session` hint cookie lets the SPA skip refresh calls for signed-out visitors.
- Account pages are no-index and require a signed-in session; visiting `/account` while signed out redirects to `/auth/login`.
- The account UI is wired to `/api/v1/*`. It needs the backend and PostgreSQL running; without them the login form will show a connection error.

## Checkout & COD

1. Add products to the cart from the shop.
2. Open `/[locale]/checkout`. Guests enter name, phone, email and address; signed-in customers can use a saved address or enter a new one.
3. COD is pre-selected as the primary payment method. UPI and cards are shown as coming soon and are disabled by the API.
4. “Review order” mirrors the browser cart into the C API, then calls `/checkout/validate` for stock, delivery charge, coupon discount and the final total.
5. “Place COD order” posts to `/orders` with an `Idempotency-Key`. The API reserves stock FEFO, clears the cart and returns the order. The success screen shows the order number and links signed-in customers to the order detail page.

Free delivery inside Kolkata applies at INR 3,000+; outside Kolkata the delivery fee is INR 120. The API is the source of truth for every total; money is stored as integer paisa.

Guest checkout is first-class: no account is required. After placing an order, the confirmation screen links to `/[locale]/track-order` where the customer enters the order number and the phone/email used at checkout. `POST /orders/track` verifies that pair and returns the order items, status timeline, address and totals without a login.

## Admin panel

Staff can open:

- Bangla: `http://localhost:3000/bn/admin`
- English: `http://localhost:3000/en/admin`

The panel reads the role from the API on every request. Allowed roles are `support`, `catalog_manager`, `admin` and `super_admin`. A customer account sees “No admin access” and can switch accounts.

What staff can do:

- **Orders:** view the full order, customer, address, items, totals and timeline; print an A4 invoice or a COD shipping label; advance/cancel/return/refund statuses.
- **Products:** create, edit, archive; edit bilingual copy, pricing, SEO, badges, highlights; create/deactivate variants; receive stock and adjust batches.
- **Categories:** create, rename, reorder, activate/deactivate and delete categories; changes flow to the header, footer, shop filters, category pages and product editor.
- **Inventory:** receive a batch, adjust quantities with a movement record, edit expiry dates, remove unused batches.
- **Customers:** open the full profile with saved addresses, orders and reviews; edit contact details, status and role; send a one-click email.
- **Reviews:** filter by product/status, approve/reject with an optional public reply, or delete.
- **Content:** edit the home announcement, hero, bestsellers, story and newsletter copy; create offers for any page (`home`, `shop`, `product`, `category`, `cart`, `checkout`, `account` or `all`); create/edit/delete pages and FAQs.

Email is sent directly when `SMTP_HOST`/`SMTP_USER`/`SMTP_PASS` (or `SMTP_URL`) are configured. Without SMTP it is queued in `outbox_events`, stored as an in-app notification, and the panel reports that delivery is queued.

Local development account created in this workspace:

| Field | Value |
|---|---|
| Email | `admin@pinkaurawellness.in` |
| Password | `PinkAura#Admin2026` |
| Role | `admin` |

This password is for local development only. To promote an account you already registered:

```powershell
& "D:\pgsql\pgsql\bin\psql.exe" -p 55432 -U crosscart -d crosscart `
    -v email="you@example.com" -f backend\scripts\promote-admin.sql
```

With Docker Compose:

```powershell
Get-Content backend\scripts\promote-admin.sql | `
  docker compose exec -T postgres psql -U crosscart -d crosscart -v email="you@example.com"
```

After promotion, sign out and sign in again (or refresh) and the “Admin panel” link appears in the account navigation.

## SSR, products and editable content

The storefront now renders product, shop, category, product-detail and home content on the server:

- Product listing/detail pages read the C catalog API when `API_INTERNAL_URL` is set, so products created or archived in the admin panel appear or disappear without a frontend rebuild. The curated local catalogue remains a build-time/runtime fallback.
- Home hero, bestsellers, story, newsletter and announcement copy come from the `storefront.home` setting. Metadata is generated from the same hero copy.
- Offers/banners are fetched server-side and rendered in the shared layout for the matching page placement.
- Admin-created pages are available at `/[locale]/info/{slug}` with their own title/SEO description.
- The cart stores a product snapshot so an API-created product can be added to the cart and checked out even though it is not part of the local demo catalogue.

### Product images

Product photos are uploaded directly to Cloudinary from the admin product editor. A product can have up to 7 images; the starred image is the primary image used on cards, the product page, cart and checkout.

Cloudinary setup:

1. Create a free Cloudinary account and copy the **Cloud name**.
2. Open **Settings → Upload → Upload presets → Add upload preset**.
3. Set **Signing mode** to **Unsigned**, choose a folder such as `pink-aura/products`, and save.
4. Add both values to the frontend environment:

```bash
NEXT_PUBLIC_CLOUDINARY_CLOUD_NAME=your-cloud-name
NEXT_PUBLIC_CLOUDINARY_UPLOAD_PRESET=pink-aura-products
```

Then open **Admin → Products → Edit product → Product images**:

- Select multiple files or drag and drop up to 7 images.
- Each image is uploaded to Cloudinary, and the returned `secure_url` and `public_id` are saved to the product in PostgreSQL.
- Use the star button to choose the primary image, arrows to reorder, and the X button to remove.
- A manual **HTTPS image URL** can still be pasted as a fallback.

Accepted files are JPG, PNG or WebP up to 8MB each. If Cloudinary is not configured, the upload area shows a setup hint and the URL field remains available.

Required for server-side data:

```bash
API_INTERNAL_URL=http://127.0.0.1:8080/api/v1
```

In Docker Compose this is already set to `http://backend:8080/api/v1`. If the API is unavailable, pages fall back to the curated catalogue and built-in bilingual copy, so builds never fail because of a missing API.


## Stack

| Layer | Technology |
|---|---|
| API | C23, CivetWeb, JSON-C |
| Database | PostgreSQL 16+ (17 recommended), libpq |
| Auth & crypto | JWT access + rotating refresh tokens, Argon2id, OpenSSL |
| Background jobs | libevent worker (outbox, reservation expiry, retries) |
| Media | Cloudinary signed uploads |
| Frontend | Next.js App Router, TypeScript, Tailwind CSS, shadcn/ui, next-intl |
| Edge | Nginx (TLS, routing, rate limits, security headers) |
| Runtime | Docker, Linux VPS (Ubuntu 24.04 LTS) |

## Quick start (Docker)

> Prerequisites: Docker Desktop with the WSL2 backend (or Docker Engine on Linux), Git.

```bash
git clone <repo-url> cross-cart-ecommarce
cd cross-cart-ecommarce
cp .env.example .env
docker compose up --build
```

- Storefront: http://localhost
- API health: http://localhost/api/v1/health
- API meta: http://localhost/api/v1/meta
- Direct frontend (dev only): http://localhost:3000
- Direct API (dev only): http://localhost:8080

PostgreSQL runs the SQL files in `backend/migrations/` on the **first** boot of the `pgdata` volume. To re-run from scratch:

```bash
docker compose down -v
docker compose up --build
```

## Local development

### Backend (Linux / WSL2)

Install dependencies on Ubuntu 24.04:

```bash
sudo apt update
sudo apt install -y build-essential gcc-14 cmake git pkg-config \
  libpq-dev libssl-dev libargon2-dev libcurl4-openssl-dev libjson-c-dev
```

Build and test:

```bash
cd backend
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=gcc-14
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/crosscart-api
```

The API reads configuration from environment variables. See `.env.example` and `backend/src/config.c`.

### Frontend (Windows / macOS / Linux)

```bash
cd frontend
npm install
npm run dev
```

Set `NEXT_PUBLIC_API_BASE_URL` (default `/api/v1`). Frontend-only browsing works using the demo catalog, but register/login, account, checkout and admin pages need the API and PostgreSQL running (for example via `docker compose up`).

For local frontend + backend development without Nginx, create `frontend/.env.local` with:

```bash
# Server-side dev proxy: /api/v1/* -> the C API
API_INTERNAL_URL=http://localhost:8080/api/v1
```

Next.js rewrites `/api/v1/*` to that URL only when `API_INTERNAL_URL` is set; in production Nginx routes the same path directly to the API.

Useful checks:

```bash
npm run typecheck
npm run lint
npm run build
```

A standalone production image is defined in `frontend/Dockerfile` and used by `docker-compose.yml`.

### Live API and frontend connection

The production API is deployed at:

```text
https://http--pink-aura-api-live--47v2fc8fhqwv.code.run/api/v1
```

Point the frontend at it through the Next.js same-origin proxy so browser cookies and checkout requests stay first-party:

```bash
NEXT_PUBLIC_API_BASE_URL=/api/v1
API_INTERNAL_URL=https://http--pink-aura-api-live--47v2fc8fhqwv.code.run/api/v1
NEXT_PUBLIC_SITE_URL=https://your-frontend-domain
```

- **Vercel / Netlify:** add all three variables in the project environment settings, then redeploy.
- **Docker / Northflank:** pass `API_INTERNAL_URL` as a build argument; the image default already points at the live API.
- **Local development:** `frontend/.env.local` uses the same values with `NEXT_PUBLIC_SITE_URL=http://localhost:3000`.

Vercel setup:

```text
1. Import https://github.com/fahimabrar44/pink-aura-api
2. Root Directory: frontend
3. Framework Preset: Next.js
4. Environment Variables: NEXT_PUBLIC_API_BASE_URL, API_INTERNAL_URL, NEXT_PUBLIC_SITE_URL
5. Deploy
```

After the first deploy, set `NEXT_PUBLIC_SITE_URL` to the generated `https://...vercel.app` URL and redeploy so canonical links and metadata are correct.

With `API_INTERNAL_URL` set, Next.js rewrites `/api/v1/*` to the live API. The browser only talks to the frontend origin, so CORS and third-party cookie restrictions do not affect login, cart or checkout.


### Database without Docker

Create a database and apply all migrations in order:

```bash
psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -f backend/migrations/0001_init.sql
psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -f backend/migrations/0002_auth_catalog.sql
psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -f backend/migrations/0003_commerce_content.sql
psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -f backend/migrations/0004_admin_control.sql
psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -f backend/migrations/0005_remove_hero_offers.sql
psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -f backend/migrations/0006_pink_aura_kolkata.sql
psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -f backend/migrations/0007_kolkata_demo_data.sql
```

## API conventions

- Base path: `/api/v1`
- JSON UTF-8, `snake_case`
- Money is integer **paisa** (`BIGINT`), never floating point
- Timestamps are UTC ISO 8601
- Errors use `{ "error": { "code", "message", "details" }, "request_id" }`
- `Idempotency-Key` is required for order creation and payment initiation

### Public

| Method | Path | Purpose |
|---|---|---|
| GET | `/categories` | Active categories with localized names and product counts |
| GET | `/categories/{slug}` | Category detail with its products |
| GET | `/products` | Product list: `q`, `category`, `featured`, `page`, `limit` |
| GET | `/products/{slug}` | Product detail |
| POST | `/newsletter` | Newsletter subscription |
| POST | `/contact` | Contact form submission |
| GET | `/health`, `/ready`, `/meta` | Liveness, readiness and runtime metadata |

### Auth & recovery

| Method | Path | Purpose |
|---|---|---|
| POST | `/auth/register` | Register with email **or** phone |
| POST | `/auth/login` | Login with email **or** phone |
| POST | `/auth/refresh` | Rotate the refresh cookie and issue an access token |
| POST | `/auth/logout` | Revoke the current session |
| GET | `/auth/me` | Current user |
| POST | `/auth/change-password` | Change password and revoke other sessions |
| GET | `/auth/sessions` | List active sessions |
| DELETE | `/auth/sessions/{id}` | Revoke one session |
| POST | `/auth/forgot-password` | Create a reset token (dev returns `debug_token`; production needs email delivery) |
| POST | `/auth/reset-password` | Consume reset token and set a new password |
| POST | `/auth/verify-email` | Consume email verification token |
| POST | `/auth/resend-verification` | Issue a new verification token |

### Cart, checkout, orders and payments

| Method | Path | Purpose |
|---|---|---|
| GET/POST/DELETE | `/cart` | Read/create/clear the active cart |
| POST | `/cart/items` | Add a variant |
| PATCH/DELETE | `/cart/items/{id}` | Change quantity/remove an item |
| POST | `/cart/merge` | Merge a guest cart into the signed-in cart |
| POST | `/checkout/validate` | Server-side totals, coupon and stock validation |
| POST | `/orders` | Place a COD order with `Idempotency-Key` |
| POST | `/orders/track` | Public order tracking by order number + email/phone |
| GET | `/orders/{id}` | Order detail for the owner |
| POST | `/orders/{id}/cancel` | Cancel a pending/confirmed order and restock |
| GET | `/payments/methods` | Enabled/available payment providers (COD live) |

### Wishlist, reviews and content

| Method | Path | Purpose |
|---|---|---|
| GET | `/wishlist` | List wishlist products |
| POST/DELETE | `/wishlist/{product_id}` | Add/remove a wishlist item |
| GET | `/products/{slug}/reviews` | Approved reviews |
| POST | `/products/{slug}/reviews` | Verified-purchase review (moderated) |
| GET | `/content/pages/{slug}` | Published page |
| GET | `/content/faqs` | Active FAQs |
| GET | `/content/banners?placement=home` | Active banners |

### Account (Bearer)

| Method | Path | Purpose |
|---|---|---|
| PATCH | `/account/profile` | Update name/email/phone |
| GET | `/account/addresses` | Address book |
| POST | `/account/addresses` | Create an address |
| PATCH | `/account/addresses/{id}` | Update an address |
| DELETE | `/account/addresses/{id}` | Delete an address |
| GET | `/account/orders` | Order history summary |
| GET | `/account/orders/{id}` | Order detail with items and status timeline |

### Admin (role re-read from DB)

| Method | Path | Purpose |
|---|---|---|
| GET | `/admin/dashboard` | Orders/revenue/customer/stock/review counts |
| GET | `/admin/orders` | Order list with customer contact |
| PATCH | `/admin/orders/{id}/status` | Controlled status transitions |
| GET | `/admin/products` | Product list |
| PATCH | `/admin/products/{id}` | Status/price/featured update |
| GET | `/admin/customers` | Customer list with order counts/spend |
| GET | `/admin/inventory` | Variant/batch stock and expiry |
| GET | `/admin/reviews` | Review queue |
| PATCH | `/admin/reviews/{id}` | Approve/reject and update aggregates |
| GET/POST | `/admin/coupons` | Coupon list/create |

The backend source is the source of truth while the API is being finalized; see `backend/openapi.yaml` and the extended admin surface in `backend/ADMIN_API.md`.


## Verification

- **Frontend:** `npm run lint`, `npm run typecheck` and `npm run build` pass; 102 routes are generated.
- **Backend compile:** built successfully with GCC 16.2 (MSYS2 UCRT64) and Clang 23.1.6, and the complete API (including cart, commerce, recovery, content, engagement and admin modules) was compiled and linked with MSVC using `backend/build-msvc.cmd`.
- **Database:** PostgreSQL 18.7 initialized locally; `0001_init.sql`, `0002_auth_catalog.sql`, `0003_commerce_content.sql`, `0004_admin_control.sql`, `0005_remove_hero_offers.sql`, `0006_pink_aura_kolkata.sql` and `0007_kolkata_demo_data.sql` applied cleanly (4 categories, 10 products, variants, batches, FAQs, pages, one home offer).
- **API smoke:** **201 checks passed** across four suites:
  - `api_smoke.mjs` — 92 checks: health, catalog, content, auth/recovery, guest cart, merge, checkout, coupon, COD order/idempotency/cancel, public order tracking by phone/email, wishlist, reviews, payments, admin 403, newsletter, contact, CORS, logout.
  - `full_api_smoke.mjs` — 45 checks: commerce totals, stock decrement/restore, order detail/history, review and content flows.
  - `admin_flow_smoke.mjs` — 21 checks: delivered order transitions, verified review moderation, admin coupon create/list.
  - `admin_control_smoke.mjs` — 43 checks: order detail, product CRUD/variants, inventory receive/adjust, customer profile/update/email, review product filter, storefront settings, offers, pages and FAQs.
- **Full-stack browser E2E:** the Next.js dev proxy routed `/api/v1/*` to the live C API. Login, account overview with real address/order data, profile save, address create, and session restoration after reload were verified in the browser with no console errors.
- **Checkout E2E:** guest checkout (new address, `UITEST1129` coupon, outside-Kolkata delivery), signed-in checkout with a saved address, server totals, COD order placement and the success-to-order-detail link were exercised in the browser with no console errors. Orders `PA-261129-0041`, `-0042` and `-0043` were created.
- **Guest checkout + public tracking E2E:** a fresh guest order (`PA-261129-0055`) was placed without signing in, then tracked from the success link using only the order number and phone number; items, status and timeline loaded with no console errors.
- **Admin panel E2E:** customer access is rejected; staff sign-in opens the dashboard; order `pending → confirmed`, product price/status save, coupon creation and every admin tab were exercised in the browser with no console errors.
- **Storefront SSR E2E:** home, shop, category, product detail and cart were re-checked after moving them to the API-backed SSR catalogue; API products appeared, an API product was added to the cart, and pages had no browser console errors.
- **Extended admin control:** order detail/invoice/label, product/variant/inventory CRUD, customer profile/email, review filters/delete, offers/pages/FAQs and home-copy editing are implemented and live-tested by `admin_control_smoke.mjs` (43 checks).
- **Environment limit:** this Windows host has an Application Control policy that blocks unsigned compiler binaries and locally built executables unpredictably (`0xC0E90002`). The extended API was built, linked, started and tested after a successful launch, but repeat builds/runs on this host may be blocked. Use Docker/Linux for reliable builds; the policy does not affect the Docker/Nginx path.
- Full details: [`VERIFICATION.md`](./VERIFICATION.md).

Run the API smoke test yourself while the API is up:

```bash
API_BASE_URL=http://127.0.0.1:8080/api/v1 node backend/tests/api_smoke.mjs
ADMIN_EMAIL=admin@pinkaurawellness.in ADMIN_PASSWORD='PinkAura#Admin2026' \
  API_BASE_URL=http://127.0.0.1:8080/api/v1 \
  node backend/tests/admin_control_smoke.mjs
```

## Environment

Copy `.env.example` to `.env` and fill in real values. Never commit `.env`.

- `POSTGRES_*` — local database credentials (compose)
- `DATABASE_URL` — API database connection string
- `JWT_SECRET` — 32+ random bytes (auth phase)
- `CLOUDINARY_*` — media uploads (catalog phase)
- `BKASH_*`, `NAGAD_*`, `SSLCOMMERZ_*` — online payment gateways (feature-flagged)
- `SMTP_*`, `SMS_*` — notifications (email is sent when SMTP is configured; otherwise queued in the outbox)

## Roadmap

| Phase | Scope |
|---|---|
| 0 (done) | Repo, API skeleton, health/meta, database schema, Compose, storefront, bilingual switch, design system |
| 1 (done) | Auth (email/phone), recovery tokens, accounts, profile, addresses, order history, RBAC and the staff admin login/gate; SMTP/SMS delivery remains external |
| 2 (done) | Category/product pages and catalog API; admin product/variant CRUD and storefront API-backed SSR catalogue; Cloudinary uploads remain external |
| 3 (done) | Guest/user cart, cart merge, checkout validation, COD order placement, FEFO stock reservation/restock, order cancel, admin order status and the complete COD checkout UI |
| 4 (done) | Wishlist, verified reviews with moderation/delete, coupon validation/admin, batches/expiry and full inventory control |
| 5 (partial) | UPI/cards/cards gateway integration and webhooks remain external; email sending works through SMTP when configured, otherwise queued |
| 6 (partial) | Pages/offers/FAQs/home-copy editing is live; reports, settings UI and full audit-log viewer remain |
| 7 | Hardening, load/security testing, production deploy |

See `REQUIREMENTS.md` for the complete 16-week plan and acceptance criteria.

## Notes for this machine

This workspace now has Node.js, Git, CMake 4.5, MSVC Build Tools 2026, GCC 16.2, Clang 23.1.6 and PostgreSQL 18.7. Docker Desktop/WSL2 is still not installed, so the Compose/Nginx path is documented but was not executed here. The local API binary is built with the signed MSVC toolchain via `backend/build-msvc.cmd`.
