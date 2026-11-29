# Cross Cart

Cross Cart is a food supplement and beauty e-commerce platform for Bangladesh: BDT pricing, Bangla/English UI, Cash on Delivery first, and bKash / Nagad / SSLCommerz ready behind feature flags.

This repository contains the product requirements and the Phase 0 application scaffold:

- `REQUIREMENTS.md` — full SRS (scope, modules, API, data model, security, delivery plan)
- `backend/` — C23 REST API on CivetWeb, PostgreSQL via libpq, CMake build, Unity tests
- `frontend/` — Next.js App Router + TypeScript + Tailwind CSS + shadcn/ui, bilingual (bn/en)
- `deploy/` — Nginx reverse proxy configuration
- `docker-compose.yml` — Postgres + API + Next.js + Nginx for local/production-like runs

## Status

Phase 0/1 foundation. The storefront is fully navigable in both locales: home, shop, all 10 product pages, category index and category pages, brand story, contact, cart, FAQ/shipping/returns/privacy/terms, branded 404, and a customer account shell. The account area includes register/login (email **or** phone), profile editing, saved addresses, order history and order detail screens wired to the API.

The C backend now covers the full customer API plus the admin core: auth and recovery, catalog, cart, checkout validation, COD order placement with FEFO stock reservation, cancellation/restock, order history, wishlist, verified reviews, content, newsletter/contact, and admin dashboard/order/product/customer/inventory/review/coupon endpoints. See `backend/openapi.yaml` and the API table below.

The API is built and exercised locally on Windows. The Docker image has not been run in this workspace. The storefront still reads the curated demo catalogue in `frontend/src/lib/catalog.ts` and uses local-storage cart until those pages are switched to the API. Online payment gateways, email/SMS delivery, Cloudinary uploads and the admin UI are external integrations still to come.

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
| `/[locale]/cart` | Local-storage cart until the cart API is wired |
| `/[locale]/checkout` | COD checkout placeholder |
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

- One identifier field accepts an email address or a Bangladesh phone number (`01XXXXXXXXX` / `+8801XXXXXXXXX`).
- Access tokens live in memory; refresh tokens are HttpOnly cookies rotated by the API.
- A non-HttpOnly `cc_session` hint cookie lets the SPA skip refresh calls for signed-out visitors.
- Account pages are no-index and require a signed-in session; visiting `/account` while signed out redirects to `/auth/login`.
- The account UI is wired to `/api/v1/*`. It needs the backend and PostgreSQL running; without them the login form will show a connection error.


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

Set `NEXT_PUBLIC_API_BASE_URL` (default `/api/v1`). Frontend-only browsing works using the demo catalog, but register/login/account pages need the API and PostgreSQL running (for example via `docker compose up`).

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


### Database without Docker

Create a database and apply the migration:

```bash
psql "$DATABASE_URL" -v ON_ERROR_STOP=1 -f backend/migrations/0001_init.sql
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

The backend source is the source of truth while the API is being finalized; see `backend/openapi.yaml`.


## Verification

- **Frontend:** `npm run lint`, `npm run typecheck` and `npm run build` pass; 98 routes are generated.
- **Backend compile:** built successfully with GCC 16.2 (MSYS2 UCRT64) and Clang 23.1.6, and the complete API (including cart, commerce, recovery, content, engagement and admin modules) was compiled and linked with MSVC using `backend/build-msvc.cmd`.
- **Database:** PostgreSQL 18.7 initialized locally; `0001_init.sql`, `0002_auth_catalog.sql` and `0003_commerce_content.sql` applied cleanly (4 categories, 10 products, variants, batches, FAQs, pages, banners).
- **API smoke:** **155 checks passed** across three suites:
  - `api_smoke.mjs` — 89 checks: health, catalog, content, auth/recovery, guest cart, merge, checkout, coupon, COD order/idempotency/cancel, wishlist, reviews, payments, admin 403, newsletter, contact, CORS, logout.
  - `full_api_smoke.mjs` — 45 checks: commerce totals, stock decrement/restore, order detail/history, review and content flows.
  - `admin_flow_smoke.mjs` — 21 checks: delivered order transitions, verified review moderation, admin coupon create/list.
- **Full-stack browser E2E:** the Next.js dev proxy routed `/api/v1/*` to the live C API. Login, account overview with real address/order data, profile save, address create, and session restoration after reload were verified in the browser with no console errors.
- **Environment limit:** this Windows host has an Application Control policy that blocks unsigned compiler binaries and locally built executables after first use (`0xC0E90002`). The signed MSVC toolchain remains usable and produced the final verified binary. Use Docker/Linux for deployment builds; the policy does not affect the Docker/Nginx path.
- Full details: [`VERIFICATION.md`](./VERIFICATION.md).

Run the API smoke test yourself while the API is up:

```bash
API_BASE_URL=http://127.0.0.1:8080/api/v1 node backend/tests/api_smoke.mjs
```

## Environment

Copy `.env.example` to `.env` and fill in real values. Never commit `.env`.

- `POSTGRES_*` — local database credentials (compose)
- `DATABASE_URL` — API database connection string
- `JWT_SECRET` — 32+ random bytes (auth phase)
- `CLOUDINARY_*` — media uploads (catalog phase)
- `BKASH_*`, `NAGAD_*`, `SSLCOMMERZ_*` — online payment gateways (feature-flagged)
- `SMTP_*`, `SMS_*` — notifications

## Roadmap

| Phase | Scope |
|---|---|
| 0 (done) | Repo, API skeleton, health/meta, database schema, Compose, storefront, bilingual switch, design system |
| 1 (API done) | Auth (email/phone), recovery tokens, accounts, profile, addresses, order history, RBAC; SMTP/SMS delivery and admin RBAC UI still to come |
| 2 (API done) | Category/product pages and catalog API completed; seed catalogue in database; Cloudinary uploads and admin product CRUD UI still to come; storefront currently reads the demo catalogue |
| 3 (API done) | Guest/user cart, cart merge, checkout validation, COD order placement, FEFO stock reservation/restock, order cancel, admin order status; frontend checkout UI is still a placeholder |
| 4 (API done) | Wishlist, verified reviews with moderation, coupon validation/admin, batches/expiry views |
| 5 | bKash/Nagad/SSLCommerz gateway integration, webhooks, email/SMS notifications |
| 6 | Reports, CMS, settings, full audit log, remaining admin UI |
| 7 | Hardening, load/security testing, production deploy |

See `REQUIREMENTS.md` for the complete 16-week plan and acceptance criteria.

## Notes for this machine

At scaffold time this Windows workspace had Node.js and Git, but **no Docker Desktop, WSL2 distribution, CMake, or C compiler** installed. The frontend can run with npm; the backend and Docker Compose require installing Docker Desktop with WSL2, or building on a Linux host/CI.
