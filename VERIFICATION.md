# Pink Aura Wellness — verification log

Date: 2026-11-29

## Environment used

| Component | Version |
|---|---|
| Windows | Application Control enabled (see limitation below) |
| Compilers | GCC 16.2.0 (MSYS2 UCRT64), Clang 23.1.6 (LLVM-MinGW), MSVC 19.52 (VS Build Tools 2026) |
| CMake | 4.5.1 |
| PostgreSQL | 18.7 (official EnterpriseDB Windows binaries) |
| Frontend | Node.js 26.13.1, npm |
| API dependencies | CivetWeb v1.16, libpq, OpenSSL 4.1, libargon2, json-c 0.19, libcurl 8.23 |

## Frontend

```bash
cd frontend
npx next typegen
npm run lint
npm run typecheck
npm run build
```

Result: all commands passed. Production build generated 102 routes (Bangla + English), including account, auth, checkout, tracking, admin, category, product, info and 404 routes.

Browser checks:
- Home, shop, product pages, categories, about, contact, info pages, cart and 404 render with no console errors.
- Real full-stack account flow through the Next.js `/api/v1` proxy: login, account overview with real address/order data, profile save, address create, and session restoration after reload.

## Backend compile

The original core was compiled with GCC 16.2 and the project's strict warning flags (`-Wall -Wextra -Wpedantic -Werror -Wshadow -Wformat=2 -Wundef`). The complete API was then compiled and linked with Clang 23 and, finally, with the signed MSVC compiler.

The repeatable Windows build is:

```bat
backend\build-msvc.cmd
```

It compiles `src/**/*.c`, CivetWeb, and links against the MSYS2 dependency import libraries. The complete API — including `cart.c`, `commerce.c`, `admin.c`, `auth_recovery.c`, `content.c`, `engagement.c` — linked successfully to `backend\build-msvc\crosscart-api.exe`.

Portability fixes made during compilation:
- CivetWeb's `remote_addr` is a fixed array, not a pointer.
- A comment containing `/api/v1/*` triggered `-Wcomment`.
- `log.c` now uses SRW locks and `gmtime_s` on Windows, pthreads/gmtime_r elsewhere.
- Fixed an unused SQL parameter bug in the admin order-status update (4 bound parameters for a 2-parameter statement).

## Database

PostgreSQL 18.7 was initialised locally and all migrations were applied with `ON_ERROR_STOP=1`:

```bash
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0001_init.sql
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0002_auth_catalog.sql
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0003_commerce_content.sql
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0004_admin_control.sql
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0005_remove_hero_offers.sql
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0006_pink_aura_kolkata.sql
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0007_kolkata_demo_data.sql
```

Result: all migrations applied cleanly.

Database-level checks:

| Data | Count |
|---|---|
| Categories | 4 |
| Products | 10 (all active) |
| Product variants | 10 |
| Inventory batches | 10 |
| FAQs | 6 |
| Published content pages | 3 |
| Home banners | 3 |
| Coupons | WELCOME10 seeded |

Password hashes are Argon2id (`$argon2id$v=19$...`), refresh token hashes are 64-character SHA-256 hex values, and logout/reset revoke sessions. Commerce tests confirmed stock decrement/reserve and restore after cancellation.

## API test suites

All suites were run against the live MSVC-built API and PostgreSQL 18.7.

### `backend/tests/api_smoke.mjs` — 92 checks

Covered:
- health, readiness and metadata
- categories/products/category detail/product detail
- content page/FAQ/banner reads and missing-page 404
- register, duplicate email, login by email and phone, `auth/me`, invalid token
- profile, addresses, account orders
- guest cart creation/cookie, add/update/merge and cookie clearing
- checkout validation, coupon discount and total arithmetic
- COD order creation, order-number format, idempotent replay, owner lookup, cancellation
- public order tracking by order number + phone and + email, wrong contact rejection
- wishlist add/list/remove
- reviews list and delivered-order requirement
- payment methods (COD live, other gateways disabled)
- admin 403 for a customer
- newsletter/contact
- email verification resend/verify
- refresh rotation, CORS, logout and refresh-after-logout
- forgot/reset password, old-password rejection, single-use reset token

### `backend/tests/full_api_smoke.mjs` — 45 checks

Covered:
- cart quantities, merge and totals
- coupon validation, shipping and order total
- order items/history, idempotency, stock decrement and cancellation/restock
- wishlist and reviews
- content endpoints
- password reset/login with the new password and email verification

### `backend/tests/admin_flow_smoke.mjs` — 21 checks

Covered:
- pending → confirmed → shipped → delivered transitions
- invalid transition rejection
- verified-purchase review creation, pending queue, approval and public visibility
- admin coupon creation and listing

**Total: 201 API checks passed.** This includes the 43-check extended admin control suite below.

## Full-stack browser test

The Next.js dev server was started with `API_INTERNAL_URL=http://127.0.0.1:18096/api/v1`, making `/api/v1/*` same-origin through the Next rewrite.

A real account was logged in through the UI:
- login redirected to `/bn/account`
- account overview loaded the real user, saved address and order data
- profile save and address create worked
- reloading restored the session through the rotating refresh cookie
- no browser console errors

## Checkout browser test

Guest and signed-in COD checkout were exercised against the live Next.js proxy and C API:

| Case | Result |
|---|---|
| Guest checkout with new address | Order `CC-261129-0042` placed |
| Coupon `UITEST1129` (5%, min INR 500) | Discount applied server-side |
| Outside-Kolkata delivery | INR 129 delivery charged |
| Signed-in checkout with new address | Order `CC-261129-0041` placed |
| Signed-in checkout with saved address | Order `CC-261129-0043` placed |
| Success screen → order detail link | Opened the real order page with items, totals and timeline |
| Public order tracking | Guest order `CC-261129-0055` tracked by order number + phone after guest checkout |
| Cart after successful order | Local cart and header count cleared |

The browser console reported no errors during any checkout step. The server recalculated subtotal, discount, delivery and total on every review; the client never sends prices.

## Admin panel browser test

| Case | Result |
|---|---|
| Customer opens `/bn/admin` | “No admin access”, with switch-account action |
| Staff sign-in at `/bn/admin` | Dashboard loaded with live counts and recent orders |
| Order status `pending → confirmed` | Order `CC-261129-0041` updated |
| Product edit drawer | Opened and saved a no-op price/status update |
| Coupon create | `UITEST1129` created and listed |
| All tabs (orders, products, inventory, customers, reviews, coupons) | Loaded with no console errors |
| Account navigation | “Admin panel” link visible only for staff roles |
| Order detail + print actions | Full order modal showed invoice/label buttons |
| Product create through UI | Created a product with a variant, 7-unit batch and storefront price |
| Product edit/variant/stock | Updated price, added a variant and received an extra batch |
| Customer drawer + email | Opened the full profile and queued a one-click email |
| Content editor | Saved home copy, created/deleted an offer |
| Content page | Created a page in the admin UI and rendered it at `/bn/info/{slug}` |

Local development admin account: `admin@pinkaurawellness.in` / `PinkAura#Admin2026` (local only, see `README.md`).

## Extended admin control build

The extended admin surface was added in `admin_catalog_extra.c`, `admin_customer_extra.c`, `admin_content_extra.c`, `admin_order_extra.c`, `admin_review_extra.c`, `admin_util.c` and `mail.c`:

- order detail for invoice/label printing
- product create/read/update/archive, variants, batches and stock adjustments
- customer full profile, profile update and one-click email
- review product filter and delete
- storefront settings, offers/banners, pages and FAQs
- SMTP delivery through libcurl, with outbox/notification fallback
- public `/content/site` for SSR home copy and active offers

Migration `0004_admin_control.sql` applied cleanly on the local PostgreSQL 18.7 database: banner subtitle/CTA/theme/body columns, banner window index and the `storefront.home` setting. `0005_remove_hero_offers.sql` removed the two placeholder hero offers; one seeded home offer remains.

The extended backend compiles and links with MSVC with zero `/W4` warnings. `backend/tests/admin_control_smoke.mjs` covers all of the new endpoints and passed **43/43** against the live extended API and PostgreSQL.

Covered by the extended suite:
- admin order detail with items and timeline
- product create, detail, full update, variant create/update, stock receive/adjust and archive
- storefront setting read/write
- offer create/update/delete
- content page create/update/delete
- FAQ create/update/delete
- customer full profile, profile update and email action (queued without SMTP)
- review list and product filter

The API was rebuilt and started after an initial Application Control block; repeat runs on this host may be blocked again. Docker/Linux remains the reliable path.

## Storefront SSR check

`npm run build` still generated 102 routes after moving home, shop, category, product and info content to server-side data with fallback, plus the dynamic tracking route. Browser smoke checks against the still-running API build confirmed:

- API-backed product cards in shop and home
- product detail pages
- cart snapshot for an API product
- no browser console errors
- home/shop pages still render when the content API returns 404 (fallback path)

The editable home copy/offers path uses the new `/content/site` endpoint. The API was verified directly; the admin Content editor saved home copy and created/deleted an offer successfully, and a page created through the admin Pages editor rendered at `/{locale}/info/{slug}` with no console errors.

## Known environment limitation

The host's Application Control policy blocks unsigned locally built executables unpredictably (`0xC0E90002`). It blocked GCC's `cc1`, LLVM-MinGW Clang, MSYS2 `psql`/`pg_ctl`, some repeated API binary runs, and initially the extended API build. The signed MSVC compiler remained usable; after a later launch the extended binary ran and completed the 43-check admin control suite. All 201 checks were run against the same PostgreSQL schema, including migrations 0004 and 0005.

For repeatable builds and runs, use Docker Desktop/WSL2 or a Linux host:

```bash
cp .env.example .env
docker compose up --build
```

The Docker image has **not** been run in this workspace because Docker/WSL2 is not installed. Run the API smoke tests against the containerized API:

```bash
API_BASE_URL=http://localhost/api/v1 node backend/tests/api_smoke.mjs
API_BASE_URL=http://localhost/api/v1 node backend/tests/full_api_smoke.mjs
```

(The admin flow test needs a user with role `admin` and its credentials.)

## Not covered / external integrations

- UPI / card gateway calls and webhooks (COD is live and verified)
- SMTP/SMS delivery for verification and password-reset tokens (dev returns `debug_token`; production requires a provider)
- Cloudinary signed uploads
- API-backed storefront catalogue rendering (the storefront still reads the curated demo catalogue; checkout/cart do use the API)
- Login rate limiting/brute-force lockout
- Full CMS/settings/audit-log admin surface and bulk inventory/stock adjustment UI
- Docker/Nginx runtime (Docker is not installed on this host)
