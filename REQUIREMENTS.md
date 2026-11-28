# Cross Cart — Food Supplement & Beauty E-commerce Platform

## Software Requirements Specification (SRS)

| Field | Value |
|---|---|
| Version | 1.1 (Core decisions confirmed) |
| Date | 27 November 2026 |
| Product | Single-vendor D2C e-commerce for food supplements & beauty products |
| Market | Bangladesh — BDT, Bangla + English |
| Backend | C23, CivetWeb, libevent, JSON-C, PostgreSQL (libpq), OpenSSL, Argon2id, Cloudinary |
| Frontend | Next.js (App Router) + TypeScript + Tailwind CSS + shadcn/ui |
| Infrastructure | Nginx, Docker, Linux VPS |
| Status | Draft — core decisions confirmed 27 Nov 2026 |

> "Cross Cart" is the confirmed brand. Domain and logo files will be added separately.

### Confirmed decisions (27 Nov 2026)

- **Brand:** Cross Cart.
- **Payments:** keep **all** options — COD, bKash, Nagad, SSLCommerz. COD goes live first; online gateways are implemented behind feature flags and enabled as merchant onboarding/credentials become available.
- **Language:** Bangla + English with a header switch; Bangla is the default.

---

## 1. Purpose & Goals

### 1.1 Purpose

Build a production-ready, mobile-first e-commerce platform to sell food supplements and beauty/cosmetic products in Bangladesh. The platform must handle catalog browsing, cart, checkout (COD first, online payments later), order fulfilment, inventory with batch/expiry tracking, verified reviews, and a complete admin back office.

### 1.2 Business goals

- Launch a fast, trustworthy storefront for supplements and cosmetics.
- Support Cash on Delivery (COD) from day one, the dominant payment method in Bangladesh.
- Prevent selling expired or near-expiry products.
- Build customer trust through authenticity badges, certifications, verified reviews, and clear policies.
- Give the admin full control of products, stock, orders, and content without writing code.

### 1.3 Success metrics (first 6 months)

| Metric | Target |
|---|---|
| Mobile Lighthouse performance | ≥ 85 |
| API p95 latency (catalog reads) | ≤ 200 ms |
| Checkout success rate (non-payment failures) | ≥ 99% |
| Oversold order rate | 0% |
| 5xx error rate under normal load | < 0.5% |
| Critical/high security findings at launch | 0 |
| Order placement → confirmation email | < 2 minutes |

### 1.4 Definitions

| Term | Meaning |
|---|---|
| SKU | Stock Keeping Unit — a unique sellable item |
| Variant | A sellable form of a product (size, flavour, shade, pack count) |
| Batch / Lot | A manufactured quantity with its own manufacturing and expiry date |
| FEFO | First-Expiry-First-Out — stock allocated by nearest expiry first |
| COD | Cash on Delivery |
| PDP | Product Detail Page |
| ISR | Incremental Static Regeneration (Next.js) |
| Soft delete | Row is hidden but retained (`deleted_at` timestamp) |

---

## 2. Scope

### 2.1 In scope (v1)

- Single-vendor store (own warehouse, own products).
- Customer storefront: home, catalog, search, product pages, cart, wishlist, checkout, account, order tracking, reviews, content pages.
- Guest checkout with order lookup.
- Admin panel: dashboard, products, categories, brands, inventory/batches, orders, customers, coupons, reviews, banners/pages/FAQ, reports, settings, audit log.
- Authentication: email/password, JWT access + rotating refresh tokens, RBAC, password reset, email verification.
- Payments: COD live first; bKash, Nagad, and SSLCommerz integrations retained behind feature flags and enabled as onboarding completes.
- Shipping: zone-based fees (inside/outside Dhaka), free-shipping threshold, manual courier tracking number.
- Inventory: stock per variant, batch/expiry, FEFO deduction, low-stock and expiry alerts.
- Reviews: verified-purchase only, admin moderation.
- Notifications: transactional email, optional SMS.
- Media: Cloudinary uploads with backend-signed uploads.
- DevOps: Docker Compose, Nginx reverse proxy, CI, backups, monitoring basics.

### 2.2 Out of scope (v1)

- Multi-vendor marketplace and seller payouts.
- Native Android/iOS apps.
- Multi-currency, international shipping, cross-border tax.
- Loyalty points, gift cards, referrals (phase 2).
- Subscription / "subscribe & save" (phase 2 — strong fit for supplements, but not v1).
- Live chat, AI recommendations, advanced personalization.
- Warehouse multi-location / ERP / accounting integration.
- Automated courier API integration (manual tracking number in v1; Pathao/Steadfast/RedX in phase 2).
- Full PDF invoice generation (print-friendly HTML invoice in v1).

### 2.3 Assumptions

1. Single vendor, one warehouse.
2. Prices are in BDT and VAT-inclusive (configurable note only; no tax engine in v1).
3. Product count < 5,000; variants < 20,000; monthly orders < 5,000 at launch.
4. COD is the primary payment method at launch. bKash, Nagad, and SSLCommerz integrations are kept in the codebase; they are enabled one by one when onboarding and credentials are ready.
5. Admin panel lives in the same Next.js app under `/admin` (separate deployment later if needed).
6. UI is bilingual with a header switch (Bangla default, English available); product content is entered once, optional translated fields in phase 2.
7. Courier tracking is entered manually by admin.
8. Development happens on Windows via WSL2 (backend) and native Node (frontend); production is Linux.
9. Legal/compliance text (supplement disclaimers, return policy, privacy policy) is reviewed by the business before launch.

---

## 3. Users, Roles & Permissions

### 3.1 Roles

| Role | Description |
|---|---|
| Guest | Unauthenticated visitor; can browse, cart, and checkout as guest |
| Customer | Registered shopper; owns orders, addresses, wishlist, reviews |
| Support Agent | Read-only orders/customers; can add internal notes; cannot change prices or settings |
| Catalog Manager | Products, categories, brands, media, inventory adjustments |
| Admin | Everything except user role management and destructive settings |
| Super Admin | Full access, including roles, settings, audit, and destructive actions |

### 3.2 Permission matrix (summary)

| Capability | Guest | Customer | Support | Catalog Mgr | Admin | Super Admin |
|---|---|---|---|---|---|---|
| Browse catalog | ✅ | ✅ | ✅ | ✅ | ✅ | ✅ |
| Place order (COD) | ✅ | ✅ | — | — | — | — |
| View own orders | — | ✅ | — | — | — | — |
| View all orders | — | — | ✅ | — | ✅ | ✅ |
| Change order status | — | Cancel own (limited) | ❌ | ❌ | ✅ | ✅ |
| Issue refund (record) | — | — | ❌ | ❌ | ✅ | ✅ |
| Manage products/categories | — | — | ❌ | ✅ | ✅ | ✅ |
| Adjust stock | — | — | ❌ | ✅ | ✅ | ✅ |
| Manage coupons | — | — | ❌ | ❌ | ✅ | ✅ |
| Moderate reviews | — | — | ❌ | ✅ | ✅ | ✅ |
| Manage content/banners | — | — | ❌ | ✅ | ✅ | ✅ |
| View reports | — | — | ❌ | ❌ | ✅ | ✅ |
| Manage users/roles | — | — | ❌ | ❌ | ❌ | ✅ |
| Store settings | — | — | ❌ | ❌ | ✅ | ✅ |
| View audit log | — | — | ❌ | ❌ | ✅ | ✅ |

All authorization is enforced server-side on every endpoint. UI hiding is never the only control.

---

## 4. Functional Requirements

Priority legend: **M** = Must for v1, **S** = Should for v1, **C** = Could / phase 2.

### 4.1 Authentication & Accounts

- **FR-AUTH-01 (M):** Register with full name, email, password, optional phone. Email must be unique (case-insensitive); phone normalized to `+8801XXXXXXXXX` and unique when provided.
- **FR-AUTH-02 (M):** Password policy: 8–128 characters; reject the top 10k common passwords (bundled list); Argon2id hashing with per-user salt.
- **FR-AUTH-03 (M):** Login by email or phone + password. Generic error message (“Invalid credentials”) to avoid account enumeration.
- **FR-AUTH-04 (M):** Issue short-lived JWT access token (15 min) and long-lived opaque refresh token (30 days). Refresh tokens rotate on every use; reuse of an old token revokes the whole session family.
- **FR-AUTH-05 (M):** Refresh token delivered as `HttpOnly; Secure; SameSite=Lax` cookie scoped to `/api/v1/auth`; access token returned in JSON and kept in memory on the frontend.
- **FR-AUTH-06 (M):** Logout revokes the current session; “logout all devices” revokes every session for the user.
- **FR-AUTH-07 (M):** Forgot password → single-use, hashed, 30-minute reset token sent by email. Always respond with the same success message regardless of whether the email exists.
- **FR-AUTH-08 (M):** Email verification token (24 h, single use). Unverified users can shop and check out, but cannot post reviews or change their email until verified.
- **FR-AUTH-09 (M):** Change password requires the current password; revokes all other sessions.
- **FR-AUTH-10 (M):** Session list for the customer (device, IP, last used, created) with individual revoke.
- **FR-AUTH-11 (M):** RBAC with roles in §3. Role and status are embedded in JWT claims and re-checked against the DB for admin actions.
- **FR-AUTH-12 (M):** Brute-force protection: 5 failed logins per account per 15 min → temporary lock; per-IP rate limits (see §5.5).
- **FR-AUTH-13 (S):** TOTP two-factor authentication for Admin/Super Admin.
- **FR-AUTH-14 (S):** Soft-delete account with data anonymization after retention period; block deletion if open orders exist.

### 4.2 Catalog

- **FR-CAT-01 (M):** Categories: max 2 levels (parent → child), slug, name, description, image, sort order, active flag.
- **FR-CAT-02 (M):** Brands: name, slug, logo, description, country, active flag.
- **FR-CAT-03 (M):** Products have: name, slug, SKU base, category, brand, short description, Markdown description, price (integer paisa), compare-at price, cost price (admin-only), status (draft/active/archived), featured flag, tags/concerns, SEO title/description, created/updated timestamps.
- **FR-CAT-04 (M):** Supplement-specific fields: product form (capsule/tablet/powder/liquid/softgel), serving size, servings per container, active ingredients, other ingredients, dosage instructions, warnings, allergen info, storage instructions, age restriction (e.g., 18+), manufacturer, importer, country of origin, certification/licence number, disclaimer.
- **FR-CAT-05 (M):** Beauty-specific fields: product form (serum/cream/lotion/cleanser/sunscreen/makeup), skin types (multi-select), concerns (acne, brightening, anti-aging, hydration, etc.), INCI ingredient list, how to use, patch-test warning, period-after-opening (PAO) months, shade/colour where applicable, country of origin.
- **FR-CAT-06 (M):** Variants: name (e.g., “60 capsules”, “30 ml”, “Shade 03”), SKU, price override, compare-at price, weight/volume, barcode (optional), active flag. Stock is tracked per variant.
- **FR-CAT-07 (M):** Variant attributes allow the PDP to render selectors (size, flavour, shade, pack count) without hardcoding.
- **FR-CAT-08 (M):** Product images: 1–8 per product, primary image, alt text required, sort order, Cloudinary `public_id` and URL stored.
- **FR-CAT-09 (M):** Draft products are invisible to the storefront; archive hides without deleting history.
- **FR-CAT-10 (M):** Related products (manual selection + fallback “same category”).
- **FR-CAT-11 (M):** SEO fields and canonical slug; slugs are unique, ASCII, editable; duplicate detection on create/update.
- **FR-CAT-12 (S):** CSV bulk import/export of products and variants with validation report.
- **FR-CAT-13 (S):** Product badges (bestseller, new, limited, vegan, halal, cruelty-free) configurable per product.

### 4.3 Search & Discovery

- **FR-SRCH-01 (M):** Full-text search across product name, brand, short description, and tags using PostgreSQL `tsvector` + `pg_trgm` for fuzzy matching. Bangla and English queries supported; input normalized to Unicode NFC.
- **FR-SRCH-02 (M):** Filters: category, brand, price range, concern, skin type, product form, rating, in-stock only, on-offer only.
- **FR-SRCH-03 (M):** Sort options: relevance, newest, price ascending, price descending, rating, best-selling.
- **FR-SRCH-04 (M):** Search suggestions/autocomplete (min 2 characters, max 8 results, 200 ms debounce).
- **FR-SRCH-05 (M):** Pagination with page size 12/24/48 (default 24), server-side total count.
- **FR-SRCH-06 (S):** Search synonyms table (e.g., “vitamin c” ↔ “ভিটামিন সি”) manageable by admin.
- **FR-SRCH-07 (S):** Zero-result page with popular categories and products.

### 4.4 Cart

- **FR-CART-01 (M):** Guest cart identified by a signed `cart_token` cookie (HttpOnly, 30 days); cart is persisted server-side.
- **FR-CART-02 (M):** Add, update quantity, remove item, clear cart. Quantity must be a positive integer and cannot exceed available stock.
- **FR-CART-03 (M):** Cart returns live price, line totals, stock warnings, and a price-change indicator if the price changed since the item was added.
- **FR-CART-04 (M):** Guest cart merges into the customer cart on login; quantities are summed and capped at available stock.
- **FR-CART-05 (M):** Coupon apply/remove on cart with clear error messages (expired, minimum order, usage limit, not applicable).
- **FR-CART-06 (M):** Free-shipping progress indicator based on the configured threshold.
- **FR-CART-07 (M):** Cart revalidates price, stock, and coupon at checkout; any change is shown before order placement.
- **FR-CART-08 (S):** “Save for later” / move to wishlist.

### 4.5 Wishlist

- **FR-WISH-01 (M):** Authenticated customers can add/remove products and view their wishlist (variants resolved to the default variant).
- **FR-WISH-02 (M):** Move wishlist item to cart; out-of-stock items are marked.
- **FR-WISH-03 (S):** Wishlist count in the header.

### 4.6 Checkout & Orders

- **FR-ORD-01 (M):** Checkout supports authenticated customers and guests. Guest provides name, phone, email, and shipping address.
- **FR-ORD-02 (M):** Address book: label, recipient, phone, division, district, thana/area, address line, postal code, default flag. Bangladesh administrative data is seeded.
- **FR-ORD-03 (M):** Shipping fee calculated by zone (Inside Dhaka / Outside Dhaka) and free above a configurable threshold. Estimated delivery days shown.
- **FR-ORD-04 (M):** Payment method selection: COD (v1) and online gateway (if enabled).
- **FR-ORD-05 (M):** Order summary shows subtotal, discount, shipping, total, and item count. All money is integer paisa.
- **FR-ORD-06 (M):** Place order requires `Idempotency-Key`; duplicate submissions return the same order, never create two.
- **FR-ORD-07 (M):** Order placement is a single DB transaction: revalidate stock → reserve stock (FEFO) → create order/items → redeem coupon → write outbox events. Partial failure rolls back everything.
- **FR-ORD-08 (M):** Human-readable order number (`CC-YYMMDD-NNNN`) plus UUID primary key.
- **FR-ORD-09 (M):** Order statuses: `pending`, `confirmed`, `processing`, `shipped`, `delivered`, `cancelled`, `return_requested`, `returned`, `refunded`. Payment status is separate: `unpaid`, `paid`, `failed`, `refunded`, `partially_refunded`.
- **FR-ORD-10 (M):** Every status change is recorded in `order_status_history` with actor, timestamp, and note. Customer sees a visual timeline.
- **FR-ORD-11 (M):** Customer can cancel while status is `pending` or `confirmed`; cancellation releases reserved stock and voids coupon redemption.
- **FR-ORD-12 (M):** Return request within 7 days of delivery for unopened products (hygiene exception for opened cosmetics/supplements, except damaged/wrong items). Admin approves/rejects; refund is recorded manually.
- **FR-ORD-13 (M):** Guest order lookup via order number + phone (rate-limited). Confirmation page also accessible via a signed order token.
- **FR-ORD-14 (M):** Order confirmation email on placement and email on each major status change.
- **FR-ORD-15 (M):** Print-friendly HTML invoice (order number, items, totals, shipping address, payment method, store details).
- **FR-ORD-16 (S):** Re-order button from order history.
- **FR-ORD-17 (S):** Abandoned checkout email after 2 hours (only with marketing consent).
- **FR-ORD-18 (S):** Stock reservation expiry job releases unpaid online orders after 30 minutes.
- **FR-ORD-19 (S):** Admin internal notes on orders (not visible to customers).

### 4.7 Payments

- **FR-PAY-01 (M):** COD: order is created as `pending`, payment status `unpaid`; admin marks payment `paid` on delivery (or via bulk action).
- **FR-PAY-02 (S):** Online payment via bKash Checkout, Nagad, and SSLCommerz hosted checkout. All three integrations are scaffolded from day one and enabled per provider when credentials/onboarding are ready. Backend initiates payment with a server-generated amount and order reference; the client never supplies the amount.
- **FR-PAY-03 (S):** Verify gateway callback/webhook signature (or hash) before trusting it; validate amount, currency, and order reference.
- **FR-PAY-04 (S):** Webhook processing is idempotent: a unique `(provider, provider_txn_id)` constraint prevents double application.
- **FR-PAY-05 (S):** Payment failures leave the order retryable until reservation expiry; failed attempts are logged with raw provider response (PII-free).
- **FR-PAY-06 (S):** Refunds are recorded in the system (manual execution at the gateway in v1) and reflected in payment status.
- **FR-PAY-07 (M):** No card data is ever stored; card entry happens only on the gateway’s hosted page.
- **FR-PAY-08 (M):** Payment provider availability is controlled by admin settings/feature flags (`cod`, `bkash`, `nagad`, `sslcommerz`). Checkout only shows enabled providers, and disabled providers cannot be selected via API.
- **FR-PAY-09 (S):** A provider health/status indicator in admin settings shows whether credentials are configured and the last webhook was received.

### 4.8 Shipping & Fulfilment

- **FR-SHIP-01 (M):** Shipping zones configured by district; fees and free-shipping threshold editable in settings.
- **FR-SHIP-02 (M):** Admin marks orders shipped with courier name and tracking number; customer sees these in order details and the shipping email.
- **FR-SHIP-03 (M):** Delivery confirmation sets order `delivered`; for COD, payment status becomes `paid`.
- **FR-SHIP-04 (S):** Courier integrations (Pathao / Steadfast / RedX) for label creation and tracking sync.

### 4.9 Inventory, Batches & Expiry

- **FR-INV-01 (M):** Stock tracked per variant with `on_hand` and `reserved`; available = on_hand − reserved.
- **FR-INV-02 (M):** Every stock change is an `inventory_movement` (type, quantity, reason, reference, actor) — the ledger is append-only.
- **FR-INV-03 (M):** Batches per variant: batch number, manufacturing date, expiry date, quantity received, quantity remaining, cost price.
- **FR-INV-04 (M):** Stock deduction uses FEFO: the batch with the earliest expiry is consumed first.
- **FR-INV-05 (M):** Expired batches are automatically blocked from sale. Near-expiry batches (configurable, default 90 days) appear in an admin report and can be discounted via a normal coupon/sale price.
- **FR-INV-06 (M):** Admin stock adjustment requires a reason; negative adjustments cannot exceed available stock.
- **FR-INV-07 (M):** Low-stock threshold per variant; low-stock list on the dashboard and optional daily email.
- **FR-INV-08 (M):** Concurrency safety: stock updates use row locks / conditional updates inside a transaction; overselling is impossible under concurrent checkouts.
- **FR-INV-09 (S):** Stock reservation release on cancellation, return, or expiry.
- **FR-INV-10 (S):** Inventory CSV export and batch-level stock report.

### 4.10 Coupons & Promotions

- **FR-CPN-01 (M):** Coupon types: percentage, fixed amount, free shipping.
- **FR-CPN-02 (M):** Rules: code (unique, case-insensitive), minimum order, maximum discount (for percentage), start/end datetime, total usage limit, per-customer limit, active flag, first-order-only flag.
- **FR-CPN-03 (M):** One coupon per order; coupons do not stack.
- **FR-CPN-04 (M):** Redemption is transactional and enforces limits under concurrency.
- **FR-CPN-05 (M):** Admin CRUD, usage statistics, and enable/disable without deleting history.
- **FR-CPN-06 (S):** Automatic promotions (e.g., category sale %, buy-X-get-Y) and flash-sale scheduling.
- **FR-CPN-07 (S):** Coupon restrictions by category/brand/product (include or exclude lists).

### 4.11 Reviews & Ratings

- **FR-REV-01 (M):** Only customers with a `delivered` order containing the product can review; one review per order item.
- **FR-REV-02 (M):** Rating 1–5, title (optional, ≤ 100 chars), body (10–2,000 chars), optional image URLs (S).
- **FR-REV-03 (M):** Reviews enter `pending` moderation; only `approved` reviews are public. Admin can approve/reject with a reason.
- **FR-REV-04 (M):** Verified-purchase badge; aggregate `avg_rating` and `review_count` recomputed transactionally.
- **FR-REV-05 (M):** Customers can edit/delete their own review while pending; after approval, editing re-enters moderation.
- **FR-REV-06 (S):** Admin reply displayed under the review.
- **FR-REV-07 (S):** Profanity/spam filter and medical-claim warning text in the review form.

### 4.12 Notifications

- **FR-NOT-01 (M):** Transactional email: verification, password reset, order confirmation, payment result, shipped, delivered, cancelled, return update.
- **FR-NOT-02 (M):** Email delivery goes through an outbox table processed by a background worker with exponential retry (max 5 attempts), so checkout never blocks on SMTP.
- **FR-NOT-03 (M):** Branded, responsive HTML email templates with plain-text fallback.
- **FR-NOT-04 (S):** SMS for order confirmation and delivery (Bangladesh SMS provider), feature-flagged.
- **FR-NOT-05 (S):** In-app notifications for customers (order status, return updates) with read/unread state.
- **FR-NOT-06 (S):** Admin low-stock and new-order alerts.

### 4.13 Admin & Back Office

- **FR-ADM-01 (M):** Dashboard: today’s orders/revenue, pending orders, low stock, expiring batches, top products (last 30 days), recent orders.
- **FR-ADM-02 (M):** Product management: create/edit/archive, variants, images (Cloudinary uploader), pricing, stock, SEO, publish/unpublish, duplicate product.
- **FR-ADM-03 (M):** Category, brand, and banner management with drag-and-drop sort order.
- **FR-ADM-04 (M):** Order management: filter by status/date/payment, detail view, status transitions (validated state machine), shipping info, internal notes, invoice, cancel, record refund.
- **FR-ADM-05 (M):** Customer management: search, view profile, addresses, order history, lifetime value, enable/disable account (support role read-only).
- **FR-ADM-06 (M):** Inventory: batch list, expiry report, stock adjustments with reason, movement history per variant.
- **FR-ADM-07 (M):** Coupon and review moderation screens.
- **FR-ADM-08 (M):** Content: banners, static pages (Markdown), FAQs, contact submissions.
- **FR-ADM-09 (M):** Reports: sales by day/month, top products, coupon usage, COD vs online, low stock, expiring batches, order status funnel; CSV export.
- **FR-ADM-10 (M):** Settings: store info, shipping fees/threshold, COD toggle, return window, support contacts, social links, currency display.
- **FR-ADM-11 (M):** Audit log for all admin mutations (who, what, before/after, IP, time), read-only.
- **FR-ADM-12 (M):** Bulk actions: mark orders confirmed/shipped, publish/unpublish products, adjust stock (with confirmation).
- **FR-ADM-13 (S):** Role management UI for Super Admin.
- **FR-ADM-14 (S):** Admin global search (orders by number/phone, products by name/SKU).

### 4.14 Content & Storefront CMS

- **FR-CMS-01 (M):** Homepage sections: hero banners (scheduled), featured categories, featured products, new arrivals, bestsellers, promo strip.
- **FR-CMS-02 (M):** Static pages by slug: About, Contact, Shipping, Returns/Refunds, Privacy, Terms, Supplement Disclaimer.
- **FR-CMS-03 (M):** FAQ grouped by topic.
- **FR-CMS-04 (M):** Contact form (name, email, phone, subject, message) with honeypot + rate limit; stored and emailed to support.
- **FR-CMS-05 (S):** Newsletter signup with double opt-in and unsubscribe.
- **FR-CMS-06 (S):** Blog/ingredient guides for SEO (Markdown, author, cover image).

### 4.15 Media Uploads

- **FR-UP-01 (M):** Admin requests an upload signature from the backend; the browser uploads directly to Cloudinary (signed upload, restricted folder).
- **FR-UP-02 (M):** Backend confirms the asset via Cloudinary Admin API (exists, correct folder, expected resource type) before attaching it to a product/page.
- **FR-UP-03 (M):** Allowed types: JPEG, PNG, WebP, AVIF; max 5 MB; max 4000×4000; images are transformed on delivery (`f_auto,q_auto,w_*`).
- **FR-UP-04 (M):** Alt text required; unused assets can be detached and deleted from Cloudinary by an admin action.
- **FR-UP-05 (S):** Product video URL (external/Cloudinary) — no self-hosted video in v1.

### 4.16 Reports & Analytics

- **FR-RPT-01 (M):** Server-side date-range reports listed in FR-ADM-09, with timezone Asia/Dhaka.
- **FR-RPT-02 (M):** CSV export streams results; no full-table loads into memory.
- **FR-RPT-03 (S):** Privacy-friendly analytics (Plausible/Umami) and GA4 e-commerce events: `view_item`, `add_to_cart`, `begin_checkout`, `purchase`.
- **FR-RPT-04 (S):** Daily sales summary email to admin.

### 4.17 Audit, Settings & Compliance

- **FR-CMP-01 (M):** Every admin mutation writes an audit record; audit records cannot be edited or deleted through the app.
- **FR-CMP-02 (M):** Store settings stored in DB (`settings` key/value with type validation) and cached at startup with invalidation on update.
- **FR-CMP-03 (M):** Product pages show required disclaimers (“food supplement, not a medicine”, “patch test before use”), certification numbers, batch/expiry where relevant, and importer/manufacturer info.
- **FR-CMP-04 (M):** Legal pages reviewed and published before launch; registration/checkout links to Terms and Privacy.
- **FR-CMP-05 (M):** Financial records retained per local tax law (default 6 years, configurable); personal data deletion respects legal retention.

---

## 5. API Requirements

### 5.1 Conventions

| Topic | Rule |
|---|---|
| Base path | `/api/v1` (same origin in production) |
| Format | JSON, UTF-8, `application/json` |
| Naming | `snake_case` for JSON fields |
| IDs | UUIDv7 (app-generated), public-facing; order numbers separate |
| Money | Integer paisa (`BIGINT`), never floats |
| Timestamps | ISO 8601 UTC (`2026-11-27T10:15:30Z`); display in Asia/Dhaka |
| Dates | `YYYY-MM-DD` |
| Pagination | `?page=1&limit=24&sort=-created_at`; max limit 100 |
| Filtering | Explicit whitelisted query params; unknown params rejected or ignored consistently |
| Compression | gzip/brotli at Nginx |
| Versioning | URL major version; additive changes only within v1; deprecation notice ≥ 30 days |
| Request ID | `X-Request-ID` echoed; generated if absent |
| Idempotency | `Idempotency-Key` required on order creation and payment initiation |
| CORS | Dev allowlist (`http://localhost:3000`); production same-origin only |
| Body limit | 1 MB JSON (uploads go directly to Cloudinary) |
| Timeouts | DB statement 5 s; external HTTP 10 s; total request 30 s |

### 5.2 Authentication flow

1. `POST /auth/login` → access token (JSON, 15 min) + refresh cookie (30 days).
2. Client stores access token in memory only; sends `Authorization: Bearer <token>`.
3. On `401 TOKEN_EXPIRED`, client calls `POST /auth/refresh` once with credentials; on success retries the original request.
4. Refresh rotates the token; reuse of a rotated token revokes the entire session family.
5. Logout calls `POST /auth/logout` and clears the cookie.

JWT claims: `sub` (user id), `role`, `sid` (session id), `iss`, `aud`, `iat`, `exp`, `jti`. Algorithm pinned to HS256 (secret ≥ 32 random bytes) or EdDSA; verification rejects any other algorithm.

CSRF: refresh/logout endpoints check `Origin` (or `Referer`) against the configured site origin; cookies are `SameSite=Lax`; state-changing API requests require `Authorization` + `Content-Type: application/json` (no form-encoded requests).

### 5.3 Error envelope

```json
{
  "error": {
    "code": "STOCK_INSUFFICIENT",
    "message": "Only 2 units are available.",
    "details": [
      { "field": "items[0].quantity", "issue": "max", "max": 2 }
    ]
  },
  "request_id": "01JCX6Z4K3T9R8Q2M1N7"
}
```

| HTTP | Codes |
|---|---|
| 400 | `VALIDATION_ERROR`, `INVALID_JSON`, `UNSUPPORTED_MEDIA_TYPE` |
| 401 | `UNAUTHORIZED`, `TOKEN_EXPIRED`, `INVALID_TOKEN` |
| 403 | `FORBIDDEN`, `ACCOUNT_DISABLED`, `EMAIL_NOT_VERIFIED` |
| 404 | `NOT_FOUND` |
| 405 | `METHOD_NOT_ALLOWED` |
| 409 | `CONFLICT`, `STOCK_INSUFFICIENT`, `COUPON_INVALID`, `COUPON_LIMIT_REACHED`, `IDEMPOTENCY_CONFLICT`, `ORDER_STATE_INVALID` |
| 413 | `PAYLOAD_TOO_LARGE` |
| 415 | `UNSUPPORTED_MEDIA_TYPE` |
| 422 | `BUSINESS_RULE_VIOLATION` (semantic validation, e.g., return window closed) |
| 429 | `RATE_LIMITED` (with `Retry-After`) |
| 500 | `INTERNAL_ERROR` |
| 503 | `SERVICE_UNAVAILABLE` (DB unavailable, maintenance) |

No stack traces, SQL, or internal file paths in responses. Error messages are safe to show to users.

### 5.4 Pagination & sorting

```json
{
  "data": [],
  "meta": { "page": 1, "limit": 24, "total": 134, "total_pages": 6 }
}
```

Sorting is whitelisted per resource (e.g., `price`, `-price`, `-created_at`, `rating`, `best_selling`, `relevance`). Unknown fields → 400.

### 5.5 Rate limits

| Scope | Limit |
|---|---|
| Global per IP | 120 req/min (burst 40) at Nginx |
| Login | 10/min per IP, 5 failures/15 min per account |
| Register | 5/hour per IP |
| Forgot password | 3/15 min per IP + per email |
| Resend verification | 3/10 min per account |
| Search suggestions | 60/min per IP |
| Order lookup (guest) | 10/min per IP |
| Contact form | 3/hour per IP |
| Authenticated API (customer) | 600 req/min |
| Admin API | 1200 req/min |

`429` includes `Retry-After`. Limits enforced at Nginx for coarse protection and in-app for auth-sensitive endpoints.

### 5.6 Endpoint catalog

#### Public catalog & content

| Method | Path | Auth | Notes |
|---|---|---|---|
| GET | `/categories` | Public | Tree, active only |
| GET | `/categories/{slug}` | Public | Includes children and product count |
| GET | `/brands` | Public | Active only |
| GET | `/products` | Public | q, category, brand, concern, skin_type, form, price_min, price_max, rating_min, in_stock, on_offer, sort, page, limit |
| GET | `/products/{slug}` | Public | Full PDP payload; variants, images, batch availability, aggregates |
| GET | `/products/{id}/related` | Public | Manual + fallback |
| GET | `/search/suggestions?q=` | Public | ≤ 8 suggestions |
| GET | `/home` | Public | Banners + curated sections (single round trip) |
| GET | `/pages/{slug}` | Public | Markdown content + SEO |
| GET | `/faqs` | Public | Grouped |
| GET | `/shipping/zones` | Public | Fees + free-shipping threshold |
| POST | `/contact` | Public | Rate-limited, honeypot |

#### Auth & account

| Method | Path | Auth | Notes |
|---|---|---|---|
| POST | `/auth/register` | Public | 201 |
| POST | `/auth/login` | Public | Access token + refresh cookie |
| POST | `/auth/refresh` | Cookie | Rotates refresh token |
| POST | `/auth/logout` | Cookie | Revokes session |
| POST | `/auth/logout-all` | Bearer | Revokes all sessions |
| POST | `/auth/verify-email` | Public | Token in body |
| POST | `/auth/resend-verification` | Bearer/email | Rate-limited |
| POST | `/auth/forgot-password` | Public | Always 200 |
| POST | `/auth/reset-password` | Public | Token + new password |
| POST | `/auth/change-password` | Bearer | Revokes other sessions |
| GET | `/auth/me` | Bearer | User + role + unread counts |
| GET | `/auth/sessions` | Bearer | Device list |
| DELETE | `/auth/sessions/{id}` | Bearer | Revoke one |

#### Customer account

| Method | Path | Auth | Notes |
|---|---|---|---|
| PATCH | `/me` | Bearer | Name, phone |
| PATCH | `/me/email` | Bearer | Requires verification flow |
| GET/POST | `/me/addresses` | Bearer | List / create |
| PATCH/DELETE | `/me/addresses/{id}` | Bearer | Ownership enforced |
| GET | `/me/orders` | Bearer | Paginated |
| GET | `/me/orders/{id}` | Bearer | Ownership enforced |
| POST | `/me/orders/{id}/cancel` | Bearer | State-machine validated |
| POST | `/me/orders/{id}/returns` | Bearer | Item-level, reason required |
| GET | `/me/returns` | Bearer | Status list |
| GET/POST | `/me/wishlist` | Bearer | List/add |
| DELETE | `/me/wishlist/{product_id}` | Bearer | Remove |
| GET | `/me/notifications` | Bearer | In-app (S) |
| PATCH | `/me/notifications/{id}` | Bearer | Mark read |

#### Cart

| Method | Path | Auth | Notes |
|---|---|---|---|
| GET | `/cart` | Cookie (guest) / Bearer | Server cart |
| POST | `/cart/items` | Cookie / Bearer | variant_id, quantity |
| PATCH | `/cart/items/{id}` | Cookie / Bearer | Quantity |
| DELETE | `/cart/items/{id}` | Cookie / Bearer | Remove |
| DELETE | `/cart` | Cookie / Bearer | Clear |
| POST | `/cart/merge` | Bearer | Merge guest cart after login |
| POST | `/cart/coupon` | Cookie / Bearer | Apply code |
| DELETE | `/cart/coupon` | Cookie / Bearer | Remove |

#### Checkout, orders & payments

| Method | Path | Auth | Notes |
|---|---|---|---|
| POST | `/checkout/validate` | Cookie / Bearer | Revalidate cart, address, coupon, stock |
| POST | `/orders` | Guest / Bearer | Idempotency-Key required |
| GET | `/orders/lookup?order_number=&phone=` | Public | Rate-limited; masked data |
| POST | `/orders/{id}/payment/initiate` | Guest token / Bearer | Returns gateway redirect URL |
| GET/POST | `/payments/callback/{provider}` | Public | Verify signature; redirect user |
| POST | `/webhooks/payments/{provider}` | Public | Signature verified; idempotent |
| GET | `/orders/{id}/invoice` | Bearer / guest token | Print-friendly HTML |
| GET | `/products/{id}/reviews` | Public | Approved only, paginated |
| POST | `/products/{id}/reviews` | Bearer | Verified purchase, enters moderation |
| PATCH/DELETE | `/reviews/{id}` | Bearer | Owner only, ownership checked |

#### Admin

| Method | Path | Role | Notes |
|---|---|---|---|
| GET | `/admin/dashboard` | Admin+ | KPIs |
| GET/POST | `/admin/products` | Catalog Mgr+ | Filters + create |
| GET/PATCH/DELETE | `/admin/products/{id}` | Catalog Mgr+ | Soft archive |
| POST | `/admin/products/{id}/duplicate` | Catalog Mgr+ | Copy draft |
| POST | `/admin/products/{id}/publish` | Catalog Mgr+ | Validation before publish |
| GET/POST | `/admin/categories` | Catalog Mgr+ | |
| PATCH/DELETE | `/admin/categories/{id}` | Catalog Mgr+ | |
| GET/POST | `/admin/brands` | Catalog Mgr+ | |
| PATCH/DELETE | `/admin/brands/{id}` | Catalog Mgr+ | |
| GET | `/admin/orders` | Support+ | Filters, pagination |
| GET | `/admin/orders/{id}` | Support+ | Full detail |
| PATCH | `/admin/orders/{id}/status` | Admin+ | Valid transitions only |
| POST | `/admin/orders/{id}/shipment` | Admin+ | Courier + tracking |
| POST | `/admin/orders/{id}/refund` | Admin+ | Record only |
| GET | `/admin/customers` | Support+ | Search |
| GET | `/admin/customers/{id}` | Support+ | Profile + orders |
| POST | `/admin/customers/{id}/status` | Admin+ | Enable/disable |
| GET | `/admin/inventory` | Catalog Mgr+ | Variant stock overview |
| GET/POST | `/admin/inventory/adjustments` | Catalog Mgr+ | Reason required |
| GET | `/admin/batches` | Catalog Mgr+ | Expiry filter |
| PATCH | `/admin/batches/{id}` | Catalog Mgr+ | Metadata/quantity correction |
| GET/POST | `/admin/coupons` | Admin+ | |
| PATCH/DELETE | `/admin/coupons/{id}` | Admin+ | Disable, not hard delete |
| GET | `/admin/reviews` | Catalog Mgr+ | Moderation queue |
| PATCH | `/admin/reviews/{id}` | Catalog Mgr+ | Approve/reject |
| GET/POST | `/admin/banners` | Catalog Mgr+ | |
| PATCH/DELETE | `/admin/banners/{id}` | Catalog Mgr+ | |
| GET/POST | `/admin/pages` | Catalog Mgr+ | Markdown pages |
| PATCH/DELETE | `/admin/pages/{id}` | Catalog Mgr+ | |
| GET/POST | `/admin/faqs` | Catalog Mgr+ | |
| PATCH/DELETE | `/admin/faqs/{id}` | Catalog Mgr+ | |
| GET | `/admin/reports/sales` | Admin+ | Date range |
| GET | `/admin/reports/inventory` | Admin+ | Low stock, expiring |
| GET | `/admin/reports/coupons` | Admin+ | Usage |
| GET | `/admin/audit-logs` | Admin+ | Read-only |
| GET/PATCH | `/admin/settings` | Admin+ | Typed settings |
| GET/POST/PATCH | `/admin/users` | Super Admin | Roles, status |
| POST | `/admin/uploads/sign` | Catalog Mgr+ | Cloudinary signature |
| POST | `/admin/uploads/confirm` | Catalog Mgr+ | Verify asset |
| GET | `/admin/contact-submissions` | Support+ | Contact form inbox |

#### System

| Method | Path | Notes |
|---|---|---|
| GET | `/health` | Liveness, no DB |
| GET | `/ready` | DB + migrations + outbox check |
| GET | `/metrics` | Prometheus format (optional, internal only) |

### 5.7 OpenAPI & documentation

- Maintain `docs/openapi.yaml` (OpenAPI 3.1) as the contract; every endpoint and error code documented.
- Serve Swagger UI at `/api/docs` in non-production; disabled or basic-auth protected in production.
- Contract tests validate representative responses against the schema in CI.

---

## 6. Data Model

PostgreSQL 16+ (17 recommended). All tables use `snake_case`, `created_at`/`updated_at` `timestamptz`, and soft deletes where history matters. IDs are UUIDv7 generated by the API.

### 6.1 Core tables

| Table | Key columns / purpose |
|---|---|
| `users` | id, email (citext, unique), phone (unique, nullable), password_hash, full_name, role, status, email_verified_at, last_login_at, deleted_at |
| `user_sessions` | id, user_id, refresh_token_hash (SHA-256), user_agent, ip, expires_at, revoked_at, last_used_at, replaced_by |
| `email_verification_tokens` | id, user_id, token_hash, expires_at, used_at |
| `password_reset_tokens` | id, user_id, token_hash, expires_at, used_at |
| `addresses` | id, user_id, label, recipient, phone, division, district, thana, address_line, postcode, is_default |
| `categories` | id, parent_id, name, slug (unique), description, image_url, sort_order, is_active |
| `brands` | id, name, slug (unique), logo_url, description, country, is_active |
| `products` | id, category_id, brand_id, name, slug (unique), sku_base, short_description, description_md, status, is_featured, price, compare_at_price, cost_price, product_type, skin_types (text[]), concerns (text[]), certifications (jsonb), seo_title, seo_description, search_tsv, avg_rating, review_count, sold_count, deleted_at |
| `product_attributes` | id, product_id, key, value — domain-specific fields (serving size, warnings, PAO, etc.) |
| `product_variants` | id, product_id, name, sku (unique), price, compare_at_price, weight_g, barcode, attributes (jsonb), is_active |
| `product_images` | id, product_id, cloudinary_public_id, url, alt_text, sort_order, is_primary |
| `inventory_batches` | id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining, cost_price, created_at |
| `inventory_movements` | id, variant_id, batch_id, type (`receive`, `sale`, `return`, `adjustment`, `release`), quantity, reference_type, reference_id, reason, actor_id, created_at |
| `carts` | id, user_id (nullable), guest_token_hash, status, expires_at |
| `cart_items` | id, cart_id, variant_id, quantity, added_price, unique(cart_id, variant_id) |
| `coupons` | id, code (unique, citext), type, value, min_order, max_discount, starts_at, ends_at, usage_limit, per_user_limit, first_order_only, is_active |
| `coupon_redemptions` | id, coupon_id, user_id, order_id, discount_amount, created_at, unique(coupon_id, order_id) |
| `orders` | id, order_number (unique), user_id (nullable), guest_email, guest_phone, status, payment_status, subtotal, discount, shipping_fee, total, currency, shipping_address (jsonb snapshot), customer_note, coupon_id, idempotency_key (unique), placed_at, cancelled_at, deleted_at |
| `order_items` | id, order_id, variant_id, product_name, variant_name, sku, quantity, unit_price, line_total, batch_allocations (jsonb) |
| `order_status_history` | id, order_id, from_status, to_status, note, actor_id, created_at |
| `payments` | id, order_id, provider, provider_txn_id, amount, status, raw_response (jsonb, PII-scrubbed), created_at, updated_at; unique(provider, provider_txn_id) |
| `shipments` | id, order_id, courier, tracking_number, status, shipped_at, delivered_at |
| `returns` | id, order_id, order_item_id, quantity, reason, status, refund_amount, admin_note, created_at, resolved_at |
| `reviews` | id, product_id, user_id, order_item_id (unique), rating, title, body, status, admin_reply, created_at; check rating 1–5 |
| `wishlist_items` | user_id, product_id, created_at, primary key(user_id, product_id) |
| `notifications` | id, user_id, type, payload (jsonb), read_at, created_at |
| `banners` | id, placement, title, image_url, link_url, sort_order, starts_at, ends_at, is_active |
| `pages` | id, slug (unique), title, body_md, seo_title, seo_description, is_published, published_at |
| `faqs` | id, category, question, answer_md, sort_order, is_active |
| `contact_submissions` | id, name, email, phone, subject, message, ip, user_agent, handled_at |
| `settings` | key (pk), value (jsonb), type, updated_by, updated_at |
| `audit_logs` | id, actor_id, action, entity_type, entity_id, before (jsonb), after (jsonb), ip, user_agent, created_at |
| `outbox_events` | id, event_type, payload (jsonb), status, attempts, next_attempt_at, last_error, created_at, processed_at |
| `idempotency_keys` | key, user_id, endpoint, request_hash, response_status, response_body, created_at, expires_at |
| `search_synonyms` | term, synonyms (text[]) — optional |
| `geo_divisions` / `geo_districts` / `geo_thanas` | Seed data for Bangladesh addresses |

### 6.2 Relationships (summary)

- `users` 1—N `addresses`, `orders`, `reviews`, `user_sessions`.
- `categories` 1—N `products`; `brands` 1—N `products`.
- `products` 1—N `product_variants`, `product_images`, `reviews`.
- `product_variants` 1—N `inventory_batches`, `inventory_movements`, `cart_items`, `order_items`.
- `orders` 1—N `order_items`, `payments`, `shipments`, `returns`, `order_status_history`.
- `coupons` 1—N `coupon_redemptions`; `orders` optionally references `coupons`.

### 6.3 Indexes & constraints

- Unique: `users.email`, `users.phone` (where not null), `products.slug`, `product_variants.sku`, `orders.order_number`, `coupons.code`, `reviews.order_item_id`, `payments(provider, provider_txn_id)`, `cart_items(cart_id, variant_id)`.
- Search: GIN on `products.search_tsv`; GIN `pg_trgm` on `products.name`; normalized name column for Bangla.
- Performance: `orders(user_id, created_at DESC)`, `orders(status, created_at)`, `inventory_batches(variant_id, expiry_date)`, `inventory_movements(variant_id, created_at)`, `outbox_events(status, next_attempt_at)`, `audit_logs(created_at)`.
- Checks: `quantity > 0`, `price >= 0`, `rating BETWEEN 1 AND 5`, `total = subtotal - discount + shipping_fee`, status enums (`CHECK` or lookup tables).
- FKs: `ON DELETE RESTRICT` for financial records; `ON DELETE CASCADE` only for carts/wishlist/session tokens.
- No hard deletes for orders, payments, inventory movements, audit logs.

### 6.4 Data rules

- Money stored as `BIGINT` paisa; all arithmetic server-side.
- Order items and shipping addresses are immutable snapshots at placement.
- Coupon redemption is created inside the order transaction.
- Review aggregates updated in the same transaction as moderation.
- Audit `before`/`after` values contain no passwords, tokens, or card data.
- Timezone: store UTC; report/display Asia/Dhaka.

---

## 7. Non-Functional Requirements

### 7.1 Performance

- **NFR-PERF-01:** Catalog list/PDP API p95 ≤ 200 ms at 50 req/s (4 vCPU, 8 GB test box); search p95 ≤ 300 ms.
- **NFR-PERF-02:** Order creation p95 ≤ 600 ms (excluding gateway redirect).
- **NFR-PERF-03:** No N+1 queries; maximum 5 SQL round trips per common API request.
- **NFR-PERF-04:** DB connection pool 10–20 per API instance; statement timeout 5 s.
- **NFR-PERF-05:** Storefront LCP ≤ 2.5 s on mobile 4G, CLS ≤ 0.1, INP ≤ 200 ms.
- **NFR-PERF-06:** Initial route JS ≤ 250 KB gzipped; images lazy-loaded below the fold.

### 7.2 Scalability

- Stateless API (no in-process session state besides caches); horizontal scaling behind Nginx.
- Shared state in PostgreSQL; outbox worker uses `FOR UPDATE SKIP LOCKED` so multiple workers are safe.
- Cart and rate-limit state avoid sticky sessions.
- Path to scale: managed Postgres, read replica, Redis for caching/rate limits, CDN, multiple API containers.

### 7.3 Availability & reliability

- Monthly uptime target 99.5% (excluding planned maintenance).
- Health checks: `/health` (process), `/ready` (DB + migrations).
- Graceful shutdown on SIGTERM: stop accepting, drain in-flight requests (10 s), close pool, flush outbox.
- Automatic container restart; DB restart policy; Nginx retry to next upstream.
- External calls have timeouts and bounded retries with backoff; checkout never depends on SMTP or Cloudinary availability.

### 7.4 Security

- **NFR-SEC-01:** OWASP Top 10 mitigations documented and tested.
- **NFR-SEC-02:** All SQL uses parameterized queries (`PQexecParams`); string-concatenated SQL is forbidden.
- **NFR-SEC-03:** Argon2id (memory ≥ 64 MiB, iterations ≥ 3, parallelism 1–4, tuned to 50–100 ms); rehash on login if parameters change.
- **NFR-SEC-04:** JWT algorithm pinned; secret ≥ 32 random bytes; tokens never logged.
- **NFR-SEC-05:** Refresh tokens random (256-bit), stored only as SHA-256 hashes, rotated, reuse-detected.
- **NFR-SEC-06:** Cookies `HttpOnly`, `Secure`, `SameSite=Lax`, scoped path.
- **NFR-SEC-07:** TLS 1.2+ (prefer 1.3) at Nginx; HSTS (1 year), HTTP→HTTPS redirect, modern ciphers.
- **NFR-SEC-08:** Security headers: CSP, `X-Content-Type-Options`, `Referrer-Policy`, `Permissions-Policy`, `X-Frame-Options: DENY` (plus `frame-ancestors`).
- **NFR-SEC-09:** Input validation on every endpoint: type, length, range, enum, UTF-8, body size; reject unknown/extra fields where practical.
- **NFR-SEC-10:** Authorization checks on every object (IDOR prevention), role checks re-read from DB for sensitive actions.
- **NFR-SEC-11:** File uploads signed and server-verified; no arbitrary URL fetching (SSRF prevention).
- **NFR-SEC-12:** Rate limits per §5.5; login lockout; generic auth errors; no account enumeration.
- **NFR-SEC-13:** Audit trail for admin mutations; logs exclude passwords, tokens, full addresses, and payment payload secrets.
- **NFR-SEC-14:** Secrets only via environment/secret store; `.env` git-ignored; no secrets in images or logs.
- **NFR-SEC-15:** Dependency pinning with checksums; weekly vulnerability scan; critical patch SLA 7 days.
- **NFR-SEC-16:** Admin 2FA (S), security headers verified by automated scan, pen-test before launch (S).

### 7.5 Privacy

- Collect only necessary personal data; publish a privacy policy.
- Data export/deletion request workflow (S), respecting financial retention.
- Analytics only with consent; no sensitive data in URL query strings.
- Payment data never touches our servers.

### 7.6 C code quality & memory safety

- **NFR-C-01:** Build with C23 (`-std=c23`), GCC 14+ or Clang 18+; Windows development in WSL2.
- **NFR-C-02:** `-Wall -Wextra -Wpedantic -Werror`; `-fstack-protector-strong`, `-D_FORTIFY_SOURCE=3`, PIE, RELRO, `-z now`.
- **NFR-C-03:** No `strcpy`, `strcat`, `sprintf`, `gets`, or unbounded reads; use `snprintf`, explicit lengths, and bounded parsing.
- **NFR-C-04:** Per-request arena allocator; every allocation checked; no leaked file descriptors or DB results (`PQclear` always).
- **NFR-C-05:** Zero `definitely lost` bytes in Valgrind for the test suite; ASan/UBSan clean in CI.
- **NFR-C-06:** `clang-tidy` (or `cppcheck`) with a curated rule set; warnings treated as errors.
- **NFR-C-07:** Thread safety: no mutable globals except config and pools protected by locks; per-request JSON objects.
- **NFR-C-08:** Central error handling; handlers return explicit status codes; no `exit()` inside request paths.
- **NFR-C-09:** Fuzz JSON/request parsing with libFuzzer (S) and enforce request size limits.
- **NFR-C-10:** Modular structure: HTTP layer, domain services, DB layer, integrations; no SQL in handlers.

### 7.7 Observability

- Structured JSON logs to stdout (ts, level, request_id, method, path, status, duration_ms, user_id, ip).
- Request ID propagated from Nginx (`X-Request-ID`) and returned to the client.
- Error logs include stack context (file:line) for operators, never returned to clients.
- Optional Prometheus metrics: request count/duration, DB pool usage, outbox backlog, order count.
- Uptime monitoring and alerts for 5xx rate, disk, DB connections, certificate expiry.
- Log retention 14–30 days; audit logs retained per policy.

### 7.8 Accessibility

- WCAG 2.1 AA for storefront and admin critical flows.
- Keyboard navigation, visible focus, semantic landmarks, labelled form fields, alt text, colour contrast ≥ 4.5:1 for text.
- Errors announced to screen readers; no colour-only status indicators.

### 7.9 Internationalization & localization

- UI languages: Bangla (default) and English via `next-intl`; all strings externalized.
- BDT formatting (`৳1,250`), Asia/Dhaka timezone, local phone/address formats.
- Product content is single-language in v1; optional translated fields later.
- Bangla font (e.g., Hind Siliguri / Anek Bangla) with proper line-height; no font flash.

### 7.10 SEO

- Server-rendered/ISR product and category pages; unique titles, meta descriptions, canonical URLs.
- JSON-LD: `Product`, `Offer`, `AggregateRating`, `BreadcrumbList`, `Organization`, `WebSite`.
- `sitemap.xml` (products, categories, pages), `robots.txt` (disallow `/admin`, `/checkout`, `/account`, `/api`).
- Open Graph/Twitter cards with product images; clean ASCII slugs; 301 redirects on slug change.
- No index for cart, checkout, account, search result pages.

### 7.11 Compatibility

- Latest 2 versions of Chrome, Edge, Firefox, Safari; iOS Safari and Android Chrome.
- Responsive from 360 px to 1920 px; touch targets ≥ 44 px.
- Graceful degradation for slow networks and images.

### 7.12 Backup & disaster recovery

- Nightly `pg_dump` plus WAL archiving if feasible; backups encrypted and off-server.
- RPO ≤ 24 h, RTO ≤ 4 h.
- Monthly restore drill into staging.
- Cloudinary retains media; critical image URLs also stored in DB.

---

## 8. Architecture

### 8.1 Topology

```text
                    ┌──────────────────────────────┐
                    │        Browser / Mobile      │
                    └──────────────┬───────────────┘
                                   │ HTTPS 443
                    ┌──────────────▼───────────────┐
                    │            Nginx             │
                    │ TLS · HTTP/2 · rate limit    │
                    │ gzip/brotli · security hdrs  │
                    └───────┬──────────────┬───────┘
                            │              │
              /api/v1/*     │              │  /*
                    ┌───────▼──────┐  ┌────▼─────────┐
                    │  C23 API     │  │  Next.js     │
                    │  CivetWeb    │  │  SSR / ISR   │
                    │  127.0.0.1   │  │  :3000       │
                    │  :8080       │  └────┬─────────┘
                    └──┬────┬───┬──┘       │
                       │    │   │          │ server fetch
                       │    │   └──────────┘
          ┌────────────▼┐  ┌▼───────────┐  ┌──────────────┐
          │ PostgreSQL  │  │ Cloudinary │  │ SMTP / SMS   │
          │ libpq pool  │  │  (media)   │  │  providers   │
          └─────────────┘  └────────────┘  └──────────────┘
                       │
              ┌────────▼─────────┐
              │ Payment gateways │
              │ bKash / Nagad /  │
              │ SSLCommerz       │
              └──────────────────┘
```

Key decision: **same-origin** — Nginx serves `/api/v1/*` from the C API and everything else from Next.js. This eliminates CORS and third-party-cookie complexity in production.

### 8.2 Components

| Component | Responsibility |
|---|---|
| Nginx | TLS termination, HTTP/2, routing, compression, static caching, rate limiting, security headers, request IDs |
| Next.js | Storefront + admin UI, SSR/ISR, SEO, image optimization, i18n |
| C API (CivetWeb) | REST endpoints, auth, validation, business logic, DB access, integrations |
| libevent worker | Background jobs: outbox emails, reservation expiry, webhook retries, reports (optional separate process) |
| PostgreSQL | Source of truth for all transactional data |
| Cloudinary | Product/page media storage and transformations |
| SMTP/SMS | Transactional notifications |
| Payment gateways | Hosted checkout + signed callbacks |
| Docker Compose | Local and production orchestration |

### 8.3 Request flow (place order)

1. Browser calls `POST /api/v1/checkout/validate` → server revalidates cart, coupon, stock, shipping fee.
2. Browser calls `POST /api/v1/orders` with `Idempotency-Key`.
3. API authenticates (Bearer or guest cart), begins transaction, locks variant rows, reserves stock FEFO, writes order + items + status history + coupon redemption + outbox event, commits.
4. API returns order; browser shows confirmation.
5. Outbox worker sends confirmation email/SMS.
6. For online payment, API initiates gateway session and returns redirect URL; callback/webhook verifies and updates payment/order atomically.

### 8.4 Stack mapping (and additions)

| Layer | Technology | Notes |
|---|---|---|
| Language | C23 | GCC 14+/Clang 18+; WSL2 for development |
| HTTP server | CivetWeb | Bind `127.0.0.1:8080` in production; TLS at Nginx |
| Async networking | libevent | Background worker (outbox, expiry, retries); CivetWeb already runs its own loop |
| API | REST + JSON | `/api/v1`, OpenAPI 3.1 |
| JSON | JSON-C | Parse/generate; size limits; per-request objects |
| Database | PostgreSQL 16+ | SQL, transactions, full-text, trigram |
| Driver | libpq | Parameterized queries + app-side connection pool |
| Auth | JWT access + opaque rotating refresh | Refresh hash stored in DB; session revocation |
| Password | Argon2id | `libargon2` (reference implementation) |
| Crypto/TLS | OpenSSL | Random bytes, HMAC, signature verification; TLS terminated by Nginx |
| Validation | Custom C validators | Per-field + semantic; mirrors frontend Zod schemas |
| Media | Cloudinary | Signed direct uploads; Admin API verification |
| Build | CMake | Targets: `api`, `worker`, `migrate`, tests |
| Tests | CTest + Unity | Unit + integration harness |
| Debug | GDB + Valgrind | ASan/UBSan builds in CI |
| Proxy | Nginx | Single origin for storefront + API |
| Containers | Docker | Multi-stage builds, non-root users |
| Hosting | Linux VPS | Ubuntu 24.04 LTS |

**Additions to the original stack (required):**

| Addition | Why |
|---|---|
| `libcurl` | HTTP client for Cloudinary Admin API, payment gateways, SMS/email APIs |
| `libargon2` | OpenSSL does not implement Argon2 |
| `pg_trgm` extension | Fuzzy/Bangla-tolerant search |
| PgBouncer (optional) | Connection pooling at scale; otherwise app-side pool |
| OpenAPI 3.1 + Swagger UI | API contract and documentation |
| GitHub Actions (or similar) | CI: build, tests, ASan, Valgrind, frontend build, Docker images |
| Playwright + k6 | E2E and load testing |
| Prometheus/Grafana (optional) | Metrics and dashboards |

### 8.5 Repository layout

```text
.
├─ backend/
│  ├─ CMakeLists.txt
│  ├─ cmake/
│  ├─ include/
│  ├─ src/
│  │  ├─ main.c
│  │  ├─ app.c / app.h
│  │  ├─ config/
│  │  ├─ http/          # server, router, middleware, request/response
│  │  ├─ modules/       # auth, users, catalog, cart, orders, payments,
│  │  │                 # inventory, reviews, admin, content
│  │  ├─ db/            # pool, transaction, migrations runner
│  │  ├─ services/      # cloudinary, mailer, payments, jwt, argon2
│  │  ├─ domain/        # models, validation, pricing, coupons, stock
│  │  └─ util/          # json, strings, time, log, ids, errors
│  ├─ migrations/       # 0001_init.sql, ...
│  ├─ tests/            # Unity tests + integration tests
│  ├─ third_party/      # pinned deps or CMake FetchContent
│  └─ Dockerfile
├─ frontend/
│  ├─ src/app/(store)/...
│  ├─ src/app/(admin)/admin/...
│  ├─ src/components/ui/    # shadcn/ui
│  ├─ src/components/store/
│  ├─ src/lib/api/
│  ├─ src/hooks/
│  ├─ messages/bn.json, en.json
│  └─ Dockerfile
├─ deploy/
│  ├─ nginx/
│  ├─ docker-compose.yml
│  └─ scripts/          # backup, restore, deploy, migrate
├─ docs/
│  ├─ openapi.yaml
│  ├─ adr/              # architecture decision records
│  └─ runbook.md
├─ .github/workflows/ci.yml
├─ .env.example
└─ REQUIREMENTS.md
```

### 8.6 Key technical decisions (ADR summary)

1. **JWT + opaque refresh** instead of server-side sessions: satisfies stateless API while allowing revocation and reuse detection.
2. **Same-origin via Nginx**: no CORS in production; first-party cookies; simpler CSP.
3. **Integer paisa**: avoids floating-point money bugs in C and SQL.
4. **FEFO batch allocation**: mandatory for expiry-sensitive supplements/cosmetics.
5. **Outbox pattern**: reliable emails/webhooks without distributed transactions.
6. **Signed direct Cloudinary upload**: keeps large files out of the C server and avoids multipart parsing.
7. **Markdown content, sanitized at render**: prevents stored XSS while keeping admin editing simple.
8. **Postgres full-text + trigram**: adequate search without adding Elasticsearch/Meilisearch in v1.
9. **libevent worker separate from CivetWeb**: CivetWeb owns HTTP; libevent runs background jobs; optional to start with cron/threads if needed.

---

## 9. Frontend Requirements

### 9.1 Stack

- Next.js (latest stable, App Router), React 19, TypeScript strict mode.
- Tailwind CSS + shadcn/ui components (Radix primitives).
- TanStack Query for server state; Zustand only for local UI state (cart drawer, filters).
- React Hook Form + Zod for all forms; schemas mirror backend validation.
- `next-intl` for Bangla/English; `next-themes` optional; `sonner` for toasts; `lucide-react` icons.
- `nuqs` (or equivalent) for URL-synced filters; TanStack Table for admin tables; Recharts for dashboard charts.
- API client: typed `fetch` wrapper with `credentials: "include"`, normalized errors, silent refresh-and-retry on 401.

### 9.2 Storefront pages

| Route | Purpose |
|---|---|
| `/` | Home: hero, categories, featured, new arrivals, bestsellers, trust badges |
| `/shop` | All products with filters/sort/pagination |
| `/category/[slug]` | Category listing (SEO canonical) |
| `/brand/[slug]` | Brand listing (optional) |
| `/product/[slug]` | PDP: gallery, variant selector, price, stock, add to cart, ingredients, usage, warnings, reviews |
| `/search` | Search results with query + filters |
| `/cart` | Cart page (drawer also available) |
| `/checkout` | Address, shipping, payment, summary |
| `/order/[number]` | Confirmation/order detail via signed token |
| `/order-lookup` | Guest lookup by order number + phone |
| `/account` | Dashboard (recent orders, addresses) |
| `/account/orders` | Order history |
| `/account/orders/[id]` | Order detail + timeline + cancel/return |
| `/account/addresses` | Address book |
| `/account/profile` | Name, phone, email |
| `/account/security` | Password, sessions |
| `/wishlist` | Saved products |
| `/auth/login`, `/auth/register` | Auth pages |
| `/auth/forgot-password`, `/auth/reset-password` | Recovery |
| `/auth/verify-email` | Verification |
| `/pages/[slug]` | About, shipping, returns, privacy, terms, disclaimer |
| `/faq` | FAQ |
| `/contact` | Contact form |
| `/admin/*` | Admin (role-guarded; see below) |

### 9.3 Admin pages

`/admin` dashboard · `/admin/products` (+ new/edit) · `/admin/categories` · `/admin/brands` · `/admin/orders` (+ detail) · `/admin/customers` (+ detail) · `/admin/inventory` · `/admin/batches` · `/admin/coupons` · `/admin/reviews` · `/admin/content/banners` · `/admin/content/pages` · `/admin/content/faqs` · `/admin/reports` · `/admin/settings` · `/admin/audit-logs` · `/admin/users` (Super Admin).

Admin uses a persistent sidebar, server-side paginated data tables, confirmation dialogs for destructive actions, and optimistic UI only where safe.

### 9.4 Shared components

Header with search + cart drawer, mega-menu, footer with policies; product card with badges and rating; price display; filter sidebar/sheet; sort select; pagination; image gallery with zoom; variant selector; quantity stepper; add-to-cart with stock awareness; coupon input; address form; checkout summary; payment method selector; order status badge/timeline; review list + form; empty/error/loading states; skeletons; toasts; dialogs; data table; image uploader; Markdown renderer with sanitization.

### 9.5 Data, auth & state rules

- Access token in memory only; never `localStorage`.
- Silent refresh on app load and on 401 (single-flight refresh).
- Cart is server state; UI updates optimistically and rolls back on error.
- Public catalog pages are Server Components with ISR; account/checkout/admin are client-heavy and protected by API authorization.
- Auth middleware only redirects for UX; never the security boundary.
- All API errors rendered as user-friendly messages; validation errors mapped to form fields.

### 9.6 UX & design

- Mobile-first; sticky add-to-cart on PDP; bottom navigation optional on mobile.
- Trust signals: authentic product badge, COD badge, delivery estimate, return policy summary, certifications, expiry/batch info.
- Supplement warnings and disclaimers displayed prominently; age-restricted products require confirmation.
- Beauty products show skin type, concerns, INCI ingredients, patch-test warning, PAO.
- Clear empty states and recovery paths (out-of-stock → notify me/wishlist).
- Brand design tokens (colour, radius, typography) in Tailwind config; consistent shadcn theme.

### 9.7 Performance budgets

- LCP ≤ 2.5 s, CLS ≤ 0.1, INP ≤ 200 ms on mobile 4G.
- Route JS ≤ 250 KB gzipped initial.
- Images via `next/image` + Cloudinary `f_auto,q_auto`, responsive `sizes`, priority only for hero.
- Fonts subset and preloaded; avoid layout shift.
- Avoid client-side waterfalls on catalog pages.

### 9.8 SEO

- Metadata API per page; canonical URLs; hreflang for bn/en.
- JSON-LD product/offer/rating/breadcrumb; `sitemap.xml`; `robots.txt`.
- ISR revalidation on publish (time-based 5 min + on-demand revalidation webhook from backend, optional).

### 9.9 Frontend testing

- Vitest + React Testing Library for components and hooks.
- Playwright E2E for critical journeys (see §10).
- axe-core accessibility checks on key pages in CI.

---

## 10. Testing & QA

### 10.1 Backend testing

| Level | Tool | Scope |
|---|---|---|
| Unit | Unity + CTest | Validation, JWT, password hashing wrappers, pricing, coupons, stock allocation, state machine |
| Integration | Unity + real Postgres (Docker) | Repositories, transactions, auth flows, order placement, concurrency |
| API/contract | C test client + OpenAPI schema validation | Status codes, payloads, errors, authz |
| Concurrency | Custom test | Parallel checkout cannot oversell; coupon limits hold |
| Memory | Valgrind, ASan/UBSan | Whole test suite; zero leaks/UB |
| Static analysis | clang-tidy / cppcheck | CI gate |
| Fuzz | libFuzzer (S) | JSON parsing and request validation |

Coverage target: ≥ 70% overall, ≥ 90% on pricing/coupon/stock/auth domain logic.

### 10.2 Frontend testing

- Unit/component tests for cart, checkout summary, coupon display, review form.
- E2E (Playwright):
  1. Guest browses → filters → adds to cart → COD checkout → confirmation → order visible in admin.
  2. Register → verify email → login → add address → place order → cancel.
  3. Delivered order → submit review → admin approves → review visible with verified badge.
  4. Coupon apply → discount correct → usage limit enforced.
  5. Admin creates product → publishes → appears in storefront.
  6. Online payment sandbox → callback → order paid (when gateway is enabled).
- Accessibility: axe scan on home, PDP, cart, checkout, login.

### 10.3 Load & security testing

- k6: 50 VUs browsing + 10 VUs checkout for 10 minutes; p95 thresholds; zero oversells.
- Rate-limit verification for auth and lookup endpoints.
- OWASP ZAP baseline scan; manual checklist for IDOR, XSS, SQLi, CSRF, open redirect, file upload.
- Dependency scan and secret scan in CI.

### 10.4 UAT checklist (business sign-off)

- Product content, prices, images, certifications correct.
- Shipping fees and free-shipping threshold correct.
- COD flow and courier tracking confirmed.
- Emails render correctly in Gmail/Outlook mobile.
- Return/refund policy matches published page.
- Admin can run a full day of operations without developer help.

---

## 11. DevOps & Deployment

### 11.1 Environments

| Environment | Purpose | Data |
|---|---|---|
| Local | WSL2 + Docker Compose | Seed data |
| Staging | Production-like VPS/container | Anonymized/seed data |
| Production | Linux VPS | Real data |

### 11.2 Docker services

`nginx`, `frontend` (Next.js standalone), `backend` (C API), `worker` (libevent jobs), `postgres`, optional `pgbouncer`, `certbot` (or host-managed certificates), `backup` cron.

Requirements: multi-stage builds, non-root users, pinned base images, health checks, resource limits, named volumes (`pgdata`, `certs`), log rotation, `restart: unless-stopped`.

### 11.3 Nginx

- TLS via Let's Encrypt; auto-renewal.
- Route `/api/v1/` → backend; `/` → Next.js.
- `client_max_body_size 2m` (JSON only; uploads go to Cloudinary).
- gzip/brotli, HTTP/2, static asset caching, `X-Request-ID`, security headers.
- `limit_req` zones and connection limits.
- Block `/admin` from search engines via `X-Robots-Tag` (defence in depth).
- WebSocket not required in v1.

### 11.4 Configuration (environment variables)

| Variable | Example / notes |
|---|---|
| `APP_ENV` | `production` / `staging` / `development` |
| `APP_BASE_URL` | `https://shop.example.com` |
| `API_PORT` | `8080` |
| `DATABASE_URL` | `postgres://user:pass@postgres:5432/crosscart` |
| `DB_POOL_SIZE` | `15` |
| `JWT_SECRET` | 32+ random bytes |
| `JWT_ISSUER` / `JWT_AUDIENCE` | `crosscart-api` / `crosscart-web` |
| `ACCESS_TOKEN_TTL` | `900` (seconds) |
| `REFRESH_TOKEN_TTL` | `2592000` (seconds) |
| `ARGON2_MEMORY_KIB` / `ARGON2_ITERATIONS` / `ARGON2_PARALLELISM` | `65536` / `3` / `1` |
| `CLOUDINARY_CLOUD_NAME` / `CLOUDINARY_API_KEY` / `CLOUDINARY_API_SECRET` | Cloudinary credentials |
| `CLOUDINARY_UPLOAD_FOLDER` | `crosscart/products` |
| `SMTP_HOST` / `SMTP_PORT` / `SMTP_USER` / `SMTP_PASS` / `MAIL_FROM` | Transactional email |
| `SMS_API_KEY` / `SMS_SENDER_ID` | Optional |
| `BKASH_*` / `NAGAD_*` / `SSLCOMMERZ_*` | Gateway credentials; feature-flagged |
| `CORS_ORIGINS` | `http://localhost:3000` in dev only |
| `LOG_LEVEL` | `info` |
| `NEXT_PUBLIC_SITE_URL` | Public site URL |
| `NEXT_PUBLIC_API_BASE_URL` | `/api/v1` |
| `NEXT_PUBLIC_CLOUDINARY_CLOUD_NAME` | For rendering images |
| `REVALIDATE_SECRET` | On-demand ISR webhook secret |

`.env.example` documents every variable; real `.env` is git-ignored with `600` permissions.

### 11.5 CI/CD

Pipeline stages:
1. Backend: configure + build (GCC/Clang), unit tests, integration tests with Postgres service, ASan job, Valgrind job, clang-tidy.
2. Frontend: install (pnpm), lint, typecheck, unit tests, build.
3. E2E: Docker Compose stack + Playwright (PR/nightly).
4. Security: dependency/secret scan.
5. Docker images built and tagged with commit SHA.
6. Manual approval → deploy to staging → smoke tests → production.
7. Rollback: redeploy previous image tag; DB migrations are forward-only and backwards-compatible for one release.

### 11.6 Monitoring & logging

- Container logs to stdout with rotation; central collection optional.
- Uptime checks for storefront, API health, checkout synthetic test.
- Alerts: 5xx rate, p95 latency, DB connections, disk > 80%, certificate < 14 days, outbox backlog > 100.
- Error tracking (Sentry/GlitchTip) optional.

### 11.7 Backups

- Nightly `pg_dump -Fc` + weekly full backup; encrypted, off-site.
- Cloudinary assets are externally durable; DB stores URLs.
- Restore runbook tested quarterly.

### 11.8 Server hardening

- Ubuntu 24.04 LTS, unattended upgrades.
- SSH keys only, root login disabled, non-standard port optional, fail2ban.
- UFW: allow 22/80/443 only; DB not exposed publicly.
- Docker daemon restricted; containers non-root; read-only root filesystem where practical.
- Secrets not baked into images.

### 11.9 Deploy & rollback runbook

Documented steps in `docs/runbook.md`: pull images → backup DB → run migrations → start services → health checks → smoke test → monitor 30 min. Rollback: stop, restore previous images, restore DB only if migration is incompatible (prefer backward-compatible migrations).

---

## 12. Delivery Plan

Assumes 1 full-time full-stack developer; 2–3 developers compress the timeline roughly 40%.

| Phase | Weeks | Deliverables |
|---|---|---|
| 0. Foundation | 1 | Repo, CMake skeleton, CivetWeb hello, Docker Compose, Postgres + migrations, health endpoints, Nginx local, Next.js + shadcn scaffold, CI skeleton |
| 1. Auth & accounts | 2–3 | Register/login/refresh/logout, password reset, email verification, RBAC, sessions, rate limits; frontend auth pages + account shell |
| 2. Catalog | 4–6 | Categories/brands/products/variants/images, Cloudinary signed uploads, admin CRUD, storefront home/shop/PDP, search + filters |
| 3. Cart & COD checkout | 7–9 | Cart (guest + merge), addresses, shipping zones, order placement with stock reservation, order emails, account orders, admin order management |
| 4. Inventory, coupons, reviews | 10–11 | Batches/expiry + FEFO, adjustments, low-stock alerts, coupons, wishlist, verified reviews + moderation, admin screens |
| 5. Online payments & notifications | 12–13 | Gateway integration + callbacks/webhooks, refunds records, SMS (optional), outbox retries |
| 6. Reports, CMS, polish | 14 | Reports + CSV, banners/pages/FAQ, settings, audit log, contact inbox |
| 7. Hardening & launch | 15–16 | E2E, load, security review, Valgrind/ASan clean, accessibility, SEO, staging UAT, production deploy, backups, monitoring |

**MVP cut line (if timeline is tight):** Phase 0–3 + basic reviews + emails = usable COD store. Coupons, wishlist, reports, online payments can follow.

Add 20% buffer for gateway approvals and compliance review.

---

## 13. Acceptance Criteria (Definition of Done)

### 13.1 Global DoD (every feature)

- Acceptance criteria met; code reviewed.
- Builds warning-free with strict flags; no new Valgrind/ASan issues.
- Unit/integration tests added; CI green.
- API documented in OpenAPI; frontend types updated.
- Authorization and validation covered by tests.
- Responsive and keyboard-accessible; axe scan clean for touched pages.
- Staging verified; rollback path known.
- Logs/audit events added where relevant.

### 13.2 Key flow acceptance criteria

- **AC-01:** A guest can find a product via search/filter, add it to cart, refresh the page, and still see the cart.
- **AC-02:** Concurrent checkouts of the last unit result in exactly one success; the other receives `409 STOCK_INSUFFICIENT`.
- **AC-03:** Placing a COD order reserves stock FEFO; cancelling restores stock and voids the coupon redemption.
- **AC-04:** Double-submitting checkout with the same `Idempotency-Key` returns the same order and never duplicates it.
- **AC-05:** Refresh tokens rotate; reusing a rotated token revokes the session family and forces re-login.
- **AC-06:** Only a customer with a delivered order item can review it, and only once.
- **AC-07:** Coupon total/per-user limits hold under concurrent requests.
- **AC-08:** Expired batches are never sold; near-expiry batches appear in the admin report.
- **AC-09:** Admin publishes a product and it appears on the storefront within 5 minutes (or immediately via revalidation).
- **AC-10:** Payment webhook duplicates are harmless; amount/reference mismatch is rejected and logged.
- **AC-11:** Order confirmation email is sent within 2 minutes even if SMTP is briefly down (outbox retry).
- **AC-12:** Under load test, API p95 meets targets, 5xx < 0.5%, and zero oversells occur.
- **AC-13:** Valgrind reports zero definite leaks for the backend test suite.
- **AC-14:** Key storefront pages meet WCAG 2.1 AA checks and Lighthouse mobile performance ≥ 85.

---

## 14. Risks & Mitigations

| Risk | Impact | Mitigation |
|---|---|---|
| Custom C auth/payment security bugs | Critical | Use vetted libs (libargon2, OpenSSL), pin algorithms, tests, external review/pen-test |
| Memory safety bugs / crashes | High | Strict flags, arena allocation, ASan/Valgrind, fuzzing, code review |
| Payment gateway onboarding/KYC delays | High | Launch COD-first; start gateway applications early; feature flags |
| Supplement/cosmetic compliance (claims, BSTI/DGDA/import permits) | High | Legal review, required metadata, disclaimers, no medical claims, moderation |
| Overselling/stock drift | High | Transactional reservations, FEFO ledger, concurrency tests |
| COD fraud/returns | Medium | Phone verification, order limits, blacklist, delivery confirmation, clear return policy |
| Cloudinary outage | Medium | Cached/optimized images, Next image cache, placeholder fallback |
| Scope creep (subscriptions, marketplace, apps) | Medium | Phase gates, MVP cut line, change control |
| Solo-developer timeline slip | Medium | 20% buffer, prioritize Phase 0–3, parallelize frontend/backend |
| Bangladesh-specific search quality (Bangla) | Medium | Trigram + synonyms, analytics on zero-result queries, tune iteratively |
| Email deliverability | Medium | SPF/DKIM/DMARC, reputable SMTP provider, plain-text fallback |
| Secret leakage | High | Env-only secrets, secret scanning, rotation runbook |

---

## 15. Decisions & Open Questions

### 15.1 Resolved (27 Nov 2026)

1. **Brand:** Cross Cart.
2. **Payments:** keep COD, bKash, Nagad, and SSLCommerz; COD live first, online providers feature-flagged until credentials are available.
3. **Language:** Bangla + English switch in the header; Bangla default.

### 15.2 Remaining questions

1. **Vendor model:** Single vendor (assumed) or multi-vendor marketplace?
2. **Guest checkout:** Allowed (assumed yes) or account required?
3. **Courier:** Manual tracking in v1 (assumed) or Pathao/Steadfast/RedX integration?
4. **Admin location:** Same Next.js app under `/admin` (assumed) or separate app/domain?
5. **Scale:** Expected SKUs, monthly orders, and peak traffic?
6. **Restricted products:** Any age-gated, prescription-only, or import-licence products?
7. **Team/timeline:** Solo or team? Target launch date? Is 16 weeks acceptable?
8. **Returns:** Confirm the 7-day unopened-only policy and hygiene exceptions.
9. **Legal:** Who provides the reviewed Terms, Privacy, Refund, Shipping, and Supplement Disclaimer text?
10. **Analytics/marketing:** GA4, Meta Pixel, or privacy-friendly analytics? Cookie consent required?
11. **Email/SMS providers:** Existing accounts (SMTP, SSLWireless, etc.) or should we choose?
12. **Gateway onboarding:** When will bKash/Nagad/SSLCommerz merchant credentials be available?
13. **Domain/logo:** Final domain and logo files?

---

*End of document — v1.1*
