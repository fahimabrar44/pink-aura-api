# Pink Aura Wellness admin API

All routes are under `/api/v1/admin` and require a staff Bearer token. The API
re-reads the account role from PostgreSQL on every request. Allowed roles:
`support`, `catalog_manager`, `admin`, `super_admin`.

Money fields are integer paisa. Timestamps are ISO 8601 UTC.

## Existing core endpoints

| Method | Path | Purpose |
|---|---|---|
| GET | `/dashboard` | Counts for today, pending/confirmed orders, revenue, customers, low stock, pending reviews |
| GET | `/orders` | Paginated order list (`status`, `q`, `page`, `limit`) |
| PATCH | `/orders/{id}/status` | Controlled status transition + timeline/restock |
| GET | `/products` | Paginated product list including drafts |
| PATCH | `/products/{id}` | Quick status/price/compare/featured update |
| GET | `/customers` | Customer list with order count and lifetime value |
| GET | `/inventory` | Batch stock/expiry rows (`low_stock`, `expiring_days`) |
| GET | `/reviews` | Review queue (`status`), now also `product` slug/UUID |
| PATCH | `/reviews/{id}` | Approve/reject + optional public reply |
| GET/POST | `/coupons` | List/create coupons |

## Extended store-control endpoints

| Method | Path | Purpose |
|---|---|---|
| GET | `/orders/{id}` | Full order detail for invoice/label printing |
| POST | `/products` | Create a product, default variant and optional initial batch |
| GET | `/products/{id}` | Full product with variants and inventory batches |
| PUT | `/products/{id}` | Full product copy/pricing/SEO/merchandising update |
| DELETE | `/products/{id}` | Archive a product and deactivate its variants |
| POST | `/products/{id}/variants` | Add a variant |
| PATCH | `/variants/{id}` | Edit variant name/SKU/price/weight/active |
| DELETE | `/variants/{id}` | Deactivate a variant |
| POST | `/inventory` | Receive a new batch |
| POST | `/inventory/adjust` | Adjust a batch quantity with an audit movement |
| PATCH | `/inventory/{batch_id}` | Update batch expiry/manufacture date |
| DELETE | `/inventory/{batch_id}` | Delete an unused batch |
| GET | `/customers/{id}` | Full profile: addresses, orders, reviews and lifetime value |
| PATCH | `/customers/{id}` | Edit name/email/phone/status/role (role changes require admin) |
| POST | `/customers/{id}/email` | Send or queue a one-click email |
| GET/POST | `/categories` | List/create storefront categories with Bangla + English copy |
| PATCH/DELETE | `/categories/{id}` | Rename, reorder, activate/deactivate or delete an empty category |
| DELETE | `/reviews/{id}` | Delete a review and recompute product aggregates |
| GET | `/content` | Home copy settings, pages, offers/banners and FAQs |
| PUT | `/content/settings/storefront.home` | Save the editable home-copy JSON |
| POST | `/banners` | Create an offer for any page placement |
| PATCH/DELETE | `/banners/{id}` | Edit/delete an offer |
| POST | `/pages` | Create a content page |
| PATCH/DELETE | `/pages/{id}` | Edit/delete a content page |
| POST | `/faqs` | Create an FAQ |
| PATCH/DELETE | `/faqs/{id}` | Edit/delete an FAQ |

## Public storefront content

| Method | Path | Purpose |
|---|---|---|
| GET | `/content/site` | Home-copy JSON + active offers for SSR |
| GET | `/content/banners?placement=all` | Active offers across all placements |
| GET | `/content/pages/{slug}` | Published page for SSR |

## Offer placements

`all`, `home`, `shop`, `product`, `category`, `cart`, `checkout`, `account`.

## Email delivery

`POST /admin/customers/{id}/email` sends synchronously through libcurl SMTP when
`SMTP_HOST`/`SMTP_USER`/`SMTP_PASS` (or `SMTP_URL`) and `MAIL_FROM` are set.
Otherwise the message is stored in `notifications` + `outbox_events` and the
response reports `{queued:true, delivery:"outbox"}`. Configure an outbox worker
in production to retry queued messages.
