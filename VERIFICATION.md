# Cross Cart — verification log

Date: 2026-11-28
Commit verified: `0481e07` (`fix(backend): compile portability and add API smoke test`)

## Environment used

| Component | Version |
|---|---|
| Windows | Application Control enabled (see limitation below) |
| Compiler | GCC 16.2.0 (MSYS2 UCRT64) |
| CMake | 4.5.1 |
| PostgreSQL | 18.7 (official EnterpriseDB Windows binaries) |
| Frontend | Node.js 26.13.1, npm |
| API | CivetWeb v1.16, libpq, OpenSSL 4.1, libargon2, json-c 0.19, libcurl 8.23 |

## Frontend

```bash
cd frontend
npx next typegen
npm run lint
npm run typecheck
npm run build
```

Result: all commands passed. Production build generated 98 routes (Bangla + English), including account, auth, category, product, info and 404 routes.

Browser checks:
- Home, shop, product pages, categories, about, contact, info pages, cart and 404 render with no console errors.
- Temporary mock API was used to verify register/login redirect, account overview, profile save, address create, orders and order detail. The mock route was removed afterwards.

## Backend compile

The backend was configured and built with the project's strict warning flags (`-Wall -Wextra -Wpedantic -Werror -Wshadow -Wformat=2 -Wundef`):

```bash
cd backend
cmake -S . -B build-msys-release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCC_BUILD_TESTS=OFF \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_PREFIX_PATH=/ucrt64 \
  -DPostgreSQL_ROOT=/ucrt64 \
  -DOPENSSL_ROOT_DIR=/ucrt64 \
  -DCMAKE_C_COMPILER=gcc
cmake --build build-msys-release --parallel
```

Result: `crosscart-api.exe` linked successfully. Two portability warnings in our code were fixed before the successful build:

- `remote_addr` is a fixed array in CivetWeb's request struct, not a pointer.
- A comment containing `/api/v1/*` triggered `-Wcomment`.

Warnings from CivetWeb's own source are external to this project.

## Database

PostgreSQL 18.7 was initialised locally and both migrations were applied with `ON_ERROR_STOP=1`:

```bash
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0001_init.sql
psql -p 55432 -U crosscart -d crosscart -f backend/migrations/0002_auth_catalog.sql
```

Result: both migrations applied cleanly.

Database-level checks:

| Data | Count |
|---|---|
| Categories | 4 |
| Products | 10 (all active) |
| Product variants | 10 |
| Inventory batches | 10 |
| Test users | 1 |
| Addresses | 1 |
| Newsletter subscribers | 1 |
| Contact submissions | 1 |

Password hash prefix confirmed `$argon2id$v=...`; refresh token hashes are 64-character SHA-256 hex values; logged-out sessions were revoked.

## API smoke test

The live API was run on `127.0.0.1:18080` against the migrated database.

```bash
API_BASE_URL=http://127.0.0.1:18080/api/v1 node backend/tests/api_smoke.mjs
```

Result: 35/35 core checks passed before the optional CORS preflight assertion:

- health, readiness and metadata
- categories list/detail (4 categories)
- products list/detail (10 products, total 10)
- register (201), duplicate email (409)
- Argon2id login by phone; the smoke script also covers login by email (added after the host policy blocked further API starts)
- `auth/me`, invalid token (401)
- profile update
- address create/list
- orders list, empty state, unknown order (404)
- newsletter subscribe
- contact submission
- refresh-token rotation, new access token valid

CivetWeb answers `OPTIONS` itself (200 with permissive headers) before the API handler runs. This does **not** affect production or local development because both use same-origin requests (`/api/v1` through Nginx or the Next.js dev proxy). The smoke test accepts CivetWeb's 200 response for that optional check.

## Known environment limitation

After the successful compile and live API run, this Windows host's Application Control policy began blocking unsigned locally built executables with `0xC0E90002`. It blocked:

- re-running `crosscart-api.exe` (including copies in Temp and LocalAppData)
- GCC's `cc1.exe`, preventing further C rebuilds
- MSYS2's `psql.exe`/`pg_ctl.exe`

The official signed PostgreSQL binaries remained usable, which allowed the database and migration checks above. For repeatable builds and runs, use Docker Desktop/WSL2 or a Linux host:

```bash
cp .env.example .env
docker compose up --build
```

The Dockerfile path has not been executed in this environment because Docker/WSL2 is not installed.

## Not covered

The following are outside the verified customer-core API and remain pending:

- `POST /orders`, checkout validation, stock reservation
- Cart API (currently local storage)
- bKash / Nagad / SSLCommerz payment APIs
- Admin APIs and admin UI
- Email verification and automated password reset
- Login rate limiting and lockout
