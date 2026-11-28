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

The C backend includes auth, catalog, account and contact/newsletter endpoints (see `backend/openapi.yaml` and the API table below) plus the initial schema/seed migration. The backend has not been compiled in this workspace (no GCC/CMake/Docker or WSL2), so build it with `docker compose` or on Linux before relying on it. The storefront currently reads the curated demo catalog in `frontend/src/lib/catalog.ts`; switching those pages to the catalog API is the next integration step once the database/API is running.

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

### Auth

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

The backend source is the source of truth while the API is being finalized; see `backend/openapi.yaml`.


## Verification

- **Frontend:** `npm run lint`, `npm run typecheck` and `npm run build` pass; 98 routes are generated.
- **Backend compile:** built successfully with GCC 16.2 (MSYS2 UCRT64), CMake 4.5 and the project's strict warning flags. Fixed two portability warnings found during that build.
- **Database:** PostgreSQL 18.7 initialized locally; both `0001_init.sql` and `0002_auth_catalog.sql` applied cleanly (4 categories, 10 products, variants and inventory seeded).
- **API smoke:** health, readiness, metadata, catalog, register and login by email **and** phone, refresh rotation, profile, addresses, orders, newsletter, contact, CORS preflight, logout and refresh-after-logout were exercised against the live API — **39/39 checks passed**.
- **Full-stack browser E2E:** the Next.js dev proxy routed `/api/v1/*` to the live C API. Register/login cookies, account overview with real address/order data, and session restoration after a page reload were verified in the browser with no console errors.
- **Environment limit:** this Windows host has an Application Control policy that starts blocking unsigned compiler binaries and locally built executables after first use (`0xC0E90002`). GCC's `cc1`, then Clang, and re-running the API binary were blocked. A portable MSVC build script (`backend/build-msvc.cmd`) is included as a fallback. Repeatable builds/runs should use Docker or Linux; this policy does not affect the Docker/Nginx deployment path.
- Full details and reproduction commands: [`VERIFICATION.md`](./VERIFICATION.md).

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
| 1 (core done) | Auth (email/phone), accounts, profile, addresses, order history, RBAC seed; email verification, password reset and admin RBAC UI still to come |
| 2 (in progress) | Category/product pages and catalog API completed; seed catalogue in database; Cloudinary uploads and admin product CRUD still to come; storefront currently reads the demo catalogue |
| 3 | Cart, COD checkout, order placement, stock reservation, admin orders (cart is local-only today; checkout is a placeholder) |
| 4 | Batches/expiry (FEFO), coupons, wishlist, verified reviews |
| 5 | bKash/Nagad/SSLCommerz, webhooks, notifications |
| 6 | Reports, CMS, settings, audit log |
| 7 | Hardening, load/security testing, production deploy |

See `REQUIREMENTS.md` for the complete 16-week plan and acceptance criteria.

## Notes for this machine

At scaffold time this Windows workspace had Node.js and Git, but **no Docker Desktop, WSL2 distribution, CMake, or C compiler** installed. The frontend can run with npm; the backend and Docker Compose require installing Docker Desktop with WSL2, or building on a Linux host/CI.
