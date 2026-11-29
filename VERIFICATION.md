# Cross Cart — verification log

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

Result: all commands passed. Production build generated 101 routes (Bangla + English), including account, auth, checkout, admin, category, product, info and 404 routes.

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

### `backend/tests/api_smoke.mjs` — 89 checks

Covered:
- health, readiness and metadata
- categories/products/category detail/product detail
- content page/FAQ/banner reads and missing-page 404
- register, duplicate email, login by email and phone, `auth/me`, invalid token
- profile, addresses, account orders
- guest cart creation/cookie, add/update/merge and cookie clearing
- checkout validation, coupon discount and total arithmetic
- COD order creation, order-number format, idempotent replay, owner lookup, cancellation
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

**Total: 155 API checks passed.**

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
| Coupon `UITEST1129` (5%, min BDT 500) | Discount applied server-side |
| Outside-Dhaka delivery | BDT 120 delivery charged |
| Signed-in checkout with new address | Order `CC-261129-0041` placed |
| Signed-in checkout with saved address | Order `CC-261129-0043` placed |
| Success screen → order detail link | Opened the real order page with items, totals and timeline |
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

Local development admin account: `admin@crosscart.local` / `CrossCart#Admin2026` (local only, see `README.md`).

## Known environment limitation

The host's Application Control policy blocks unsigned locally built executables after they have been used once (`0xC0E90002`). It blocked GCC's `cc1`, LLVM-MinGW Clang, MSYS2 `psql`/`pg_ctl`, and some repeated API binary runs. The signed MSVC compiler remained usable and produced the final binary used for the 155 checks.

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

- bKash / Nagad / SSLCommerz gateway calls and webhooks (COD is live and verified)
- SMTP/SMS delivery for verification and password-reset tokens (dev returns `debug_token`; production requires a provider)
- Cloudinary signed uploads
- API-backed storefront catalogue rendering (the storefront still reads the curated demo catalogue; checkout/cart do use the API)
- Login rate limiting/brute-force lockout
- Full CMS/settings/audit-log admin surface and bulk inventory/stock adjustment UI
- Docker/Nginx runtime (Docker is not installed on this host)
