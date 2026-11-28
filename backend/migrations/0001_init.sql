-- Cross Cart — initial schema
-- PostgreSQL 16+
--
-- Conventions:
--   * UUID primary keys (application may supply UUIDv7; gen_random_uuid is the fallback)
--   * timestamptz everywhere, stored in UTC
--   * money is BIGINT paisa (BDT 1.00 = 100)
--   * financial rows are never hard-deleted

BEGIN;

CREATE EXTENSION IF NOT EXISTS citext;
CREATE EXTENSION IF NOT EXISTS pg_trgm;

CREATE OR REPLACE FUNCTION set_updated_at()
RETURNS trigger
LANGUAGE plpgsql
AS $$
BEGIN
    NEW.updated_at = now();
    RETURN NEW;
END;
$$;

-- ---------------------------------------------------------------------------
-- Identity & access
-- ---------------------------------------------------------------------------

CREATE TABLE users (
    id               uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    email            citext NOT NULL,
    phone            text,
    password_hash    text NOT NULL,
    full_name        text NOT NULL CHECK (char_length(full_name) BETWEEN 1 AND 120),
    role             text NOT NULL DEFAULT 'customer'
                     CHECK (role IN ('customer', 'support', 'catalog_manager', 'admin', 'super_admin')),
    status           text NOT NULL DEFAULT 'active'
                     CHECK (status IN ('active', 'disabled')),
    email_verified_at timestamptz,
    last_login_at    timestamptz,
    created_at       timestamptz NOT NULL DEFAULT now(),
    updated_at       timestamptz NOT NULL DEFAULT now(),
    deleted_at       timestamptz,
    CONSTRAINT users_phone_format
        CHECK (phone IS NULL OR phone ~ '^\+8801[3-9][0-9]{8}$')
);

CREATE UNIQUE INDEX users_email_active_key ON users (email) WHERE deleted_at IS NULL;
CREATE UNIQUE INDEX users_phone_active_key ON users (phone) WHERE phone IS NOT NULL AND deleted_at IS NULL;

CREATE TABLE user_sessions (
    id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    user_id            uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    refresh_token_hash text NOT NULL UNIQUE,
    user_agent         text,
    ip                 inet,
    expires_at         timestamptz NOT NULL,
    revoked_at         timestamptz,
    last_used_at       timestamptz NOT NULL DEFAULT now(),
    replaced_by        uuid REFERENCES user_sessions(id) ON DELETE SET NULL,
    created_at         timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX user_sessions_user_idx ON user_sessions (user_id, created_at DESC);

CREATE TABLE email_verification_tokens (
    id         uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    user_id    uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    token_hash text NOT NULL UNIQUE,
    expires_at timestamptz NOT NULL,
    used_at    timestamptz,
    created_at timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX email_verification_tokens_user_idx ON email_verification_tokens (user_id);

CREATE TABLE password_reset_tokens (
    id         uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    user_id    uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    token_hash text NOT NULL UNIQUE,
    expires_at timestamptz NOT NULL,
    used_at    timestamptz,
    created_at timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX password_reset_tokens_user_idx ON password_reset_tokens (user_id);

CREATE TABLE addresses (
    id           uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    user_id      uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    label        text NOT NULL DEFAULT 'Home',
    recipient    text NOT NULL CHECK (char_length(recipient) BETWEEN 1 AND 120),
    phone        text NOT NULL CHECK (phone ~ '^\+8801[3-9][0-9]{8}$'),
    division     text NOT NULL,
    district     text NOT NULL,
    thana        text NOT NULL,
    address_line text NOT NULL CHECK (char_length(address_line) BETWEEN 3 AND 500),
    postcode     text,
    is_default   boolean NOT NULL DEFAULT false,
    created_at   timestamptz NOT NULL DEFAULT now(),
    updated_at   timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX addresses_user_idx ON addresses (user_id);
CREATE UNIQUE INDEX addresses_one_default_per_user ON addresses (user_id) WHERE is_default;

-- ---------------------------------------------------------------------------
-- Catalog
-- ---------------------------------------------------------------------------

CREATE TABLE categories (
    id          uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    parent_id   uuid REFERENCES categories(id) ON DELETE SET NULL,
    name        text NOT NULL CHECK (char_length(name) BETWEEN 1 AND 120),
    slug        text NOT NULL UNIQUE CHECK (slug ~ '^[a-z0-9]+(?:-[a-z0-9]+)*$'),
    description text,
    image_url   text,
    sort_order  integer NOT NULL DEFAULT 0,
    is_active   boolean NOT NULL DEFAULT true,
    created_at  timestamptz NOT NULL DEFAULT now(),
    updated_at  timestamptz NOT NULL DEFAULT now(),
    CONSTRAINT categories_no_self_parent CHECK (parent_id IS NULL OR parent_id <> id)
);

CREATE INDEX categories_parent_idx ON categories (parent_id, sort_order);

CREATE TABLE brands (
    id          uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    name        text NOT NULL CHECK (char_length(name) BETWEEN 1 AND 120),
    slug        text NOT NULL UNIQUE CHECK (slug ~ '^[a-z0-9]+(?:-[a-z0-9]+)*$'),
    logo_url    text,
    description text,
    country     text,
    is_active   boolean NOT NULL DEFAULT true,
    created_at  timestamptz NOT NULL DEFAULT now(),
    updated_at  timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE products (
    id                uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    category_id       uuid NOT NULL REFERENCES categories(id) ON DELETE RESTRICT,
    brand_id          uuid REFERENCES brands(id) ON DELETE SET NULL,
    name              text NOT NULL CHECK (char_length(name) BETWEEN 1 AND 200),
    slug              text NOT NULL UNIQUE CHECK (slug ~ '^[a-z0-9]+(?:-[a-z0-9]+)*$'),
    sku_base          text,
    short_description text,
    description_md    text,
    status            text NOT NULL DEFAULT 'draft'
                      CHECK (status IN ('draft', 'active', 'archived')),
    is_featured       boolean NOT NULL DEFAULT false,
    price             bigint NOT NULL CHECK (price >= 0),
    compare_at_price  bigint CHECK (compare_at_price IS NULL OR compare_at_price >= 0),
    cost_price        bigint CHECK (cost_price IS NULL OR cost_price >= 0),
    product_type      text,
    skin_types        text[] NOT NULL DEFAULT '{}',
    concerns          text[] NOT NULL DEFAULT '{}',
    certifications    jsonb NOT NULL DEFAULT '[]'::jsonb,
    age_restricted    boolean NOT NULL DEFAULT false,
    seo_title         text,
    seo_description   text,
    search_tsv        tsvector GENERATED ALWAYS AS (
                          setweight(to_tsvector('simple', coalesce(name, '')), 'A')
                          || setweight(to_tsvector('simple', coalesce(short_description, '')), 'B')
                      ) STORED,
    avg_rating        numeric(3, 2) NOT NULL DEFAULT 0 CHECK (avg_rating BETWEEN 0 AND 5),
    review_count      integer NOT NULL DEFAULT 0 CHECK (review_count >= 0),
    sold_count        integer NOT NULL DEFAULT 0 CHECK (sold_count >= 0),
    created_at        timestamptz NOT NULL DEFAULT now(),
    updated_at        timestamptz NOT NULL DEFAULT now(),
    deleted_at        timestamptz,
    CONSTRAINT products_compare_at_price_ck
        CHECK (compare_at_price IS NULL OR compare_at_price >= price)
);

CREATE INDEX products_category_idx ON products (category_id);
CREATE INDEX products_brand_idx ON products (brand_id);
CREATE INDEX products_status_idx ON products (status) WHERE deleted_at IS NULL;
CREATE INDEX products_featured_idx ON products (is_featured) WHERE status = 'active' AND deleted_at IS NULL;
CREATE INDEX products_search_idx ON products USING GIN (search_tsv);
CREATE INDEX products_name_trgm_idx ON products USING GIN (name gin_trgm_ops);

CREATE TABLE product_attributes (
    id         uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    product_id uuid NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    key        text NOT NULL,
    value      text NOT NULL,
    sort_order integer NOT NULL DEFAULT 0,
    UNIQUE (product_id, key)
);

CREATE TABLE product_variants (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    product_id      uuid NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    name            text NOT NULL CHECK (char_length(name) BETWEEN 1 AND 120),
    sku             text NOT NULL UNIQUE CHECK (char_length(sku) BETWEEN 1 AND 64),
    price           bigint NOT NULL CHECK (price >= 0),
    compare_at_price bigint CHECK (compare_at_price IS NULL OR compare_at_price >= 0),
    weight_g        integer CHECK (weight_g IS NULL OR weight_g >= 0),
    barcode         text,
    attributes      jsonb NOT NULL DEFAULT '{}'::jsonb,
    is_active       boolean NOT NULL DEFAULT true,
    created_at      timestamptz NOT NULL DEFAULT now(),
    updated_at      timestamptz NOT NULL DEFAULT now(),
    CONSTRAINT product_variants_compare_at_ck
        CHECK (compare_at_price IS NULL OR compare_at_price >= price)
);

CREATE INDEX product_variants_product_idx ON product_variants (product_id);

CREATE TABLE product_images (
    id                    uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    product_id            uuid NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    cloudinary_public_id  text NOT NULL,
    url                   text NOT NULL,
    alt_text              text NOT NULL CHECK (char_length(alt_text) BETWEEN 1 AND 200),
    sort_order            integer NOT NULL DEFAULT 0,
    is_primary            boolean NOT NULL DEFAULT false,
    created_at            timestamptz NOT NULL DEFAULT now()
);

CREATE UNIQUE INDEX product_images_public_id_key ON product_images (cloudinary_public_id);
CREATE INDEX product_images_product_idx ON product_images (product_id, sort_order);
CREATE UNIQUE INDEX product_images_one_primary ON product_images (product_id) WHERE is_primary;

-- ---------------------------------------------------------------------------
-- Inventory
-- ---------------------------------------------------------------------------

CREATE TABLE inventory_batches (
    id            uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    variant_id    uuid NOT NULL REFERENCES product_variants(id) ON DELETE CASCADE,
    batch_no      text NOT NULL CHECK (char_length(batch_no) BETWEEN 1 AND 64),
    mfg_date      date,
    expiry_date   date,
    qty_received  integer NOT NULL CHECK (qty_received >= 0),
    qty_remaining integer NOT NULL CHECK (qty_remaining >= 0),
    cost_price    bigint CHECK (cost_price IS NULL OR cost_price >= 0),
    received_at   timestamptz NOT NULL DEFAULT now(),
    created_at    timestamptz NOT NULL DEFAULT now(),
    UNIQUE (variant_id, batch_no),
    CONSTRAINT inventory_batches_qty_ck CHECK (qty_remaining <= qty_received),
    CONSTRAINT inventory_batches_dates_ck
        CHECK (mfg_date IS NULL OR expiry_date IS NULL OR expiry_date >= mfg_date)
);

CREATE INDEX inventory_batches_variant_expiry_idx
    ON inventory_batches (variant_id, expiry_date) WHERE qty_remaining > 0;

CREATE TABLE inventory_movements (
    id             uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    variant_id     uuid NOT NULL REFERENCES product_variants(id) ON DELETE RESTRICT,
    batch_id       uuid REFERENCES inventory_batches(id) ON DELETE SET NULL,
    type           text NOT NULL
                   CHECK (type IN ('receive', 'sale', 'return', 'adjustment', 'release')),
    quantity       integer NOT NULL CHECK (quantity <> 0),
    reference_type text,
    reference_id   uuid,
    reason         text,
    actor_id       uuid REFERENCES users(id) ON DELETE SET NULL,
    created_at     timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX inventory_movements_variant_idx ON inventory_movements (variant_id, created_at DESC);
CREATE INDEX inventory_movements_reference_idx ON inventory_movements (reference_type, reference_id);

-- ---------------------------------------------------------------------------
-- Cart
-- ---------------------------------------------------------------------------

CREATE TABLE carts (
    id               uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    user_id          uuid REFERENCES users(id) ON DELETE CASCADE,
    guest_token_hash text,
    status           text NOT NULL DEFAULT 'active'
                     CHECK (status IN ('active', 'converted', 'abandoned')),
    expires_at       timestamptz NOT NULL DEFAULT (now() + interval '30 days'),
    created_at       timestamptz NOT NULL DEFAULT now(),
    updated_at       timestamptz NOT NULL DEFAULT now(),
    CONSTRAINT carts_owner_ck CHECK (user_id IS NOT NULL OR guest_token_hash IS NOT NULL)
);

CREATE UNIQUE INDEX carts_one_active_per_user
    ON carts (user_id) WHERE user_id IS NOT NULL AND status = 'active';
CREATE UNIQUE INDEX carts_guest_token_key
    ON carts (guest_token_hash) WHERE guest_token_hash IS NOT NULL;

CREATE TABLE cart_items (
    id          uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    cart_id     uuid NOT NULL REFERENCES carts(id) ON DELETE CASCADE,
    variant_id  uuid NOT NULL REFERENCES product_variants(id) ON DELETE RESTRICT,
    quantity    integer NOT NULL CHECK (quantity > 0),
    added_price bigint NOT NULL CHECK (added_price >= 0),
    created_at  timestamptz NOT NULL DEFAULT now(),
    updated_at  timestamptz NOT NULL DEFAULT now(),
    UNIQUE (cart_id, variant_id)
);

CREATE INDEX cart_items_cart_idx ON cart_items (cart_id);

-- ---------------------------------------------------------------------------
-- Promotions
-- ---------------------------------------------------------------------------

CREATE TABLE coupons (
    id               uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    code             citext NOT NULL UNIQUE,
    description      text,
    type             text NOT NULL CHECK (type IN ('percent', 'fixed', 'free_shipping')),
    value            bigint NOT NULL DEFAULT 0 CHECK (value >= 0),
    min_order        bigint NOT NULL DEFAULT 0 CHECK (min_order >= 0),
    max_discount     bigint CHECK (max_discount IS NULL OR max_discount >= 0),
    starts_at        timestamptz NOT NULL DEFAULT now(),
    ends_at          timestamptz,
    usage_limit      integer CHECK (usage_limit IS NULL OR usage_limit > 0),
    per_user_limit   integer CHECK (per_user_limit IS NULL OR per_user_limit > 0),
    first_order_only boolean NOT NULL DEFAULT false,
    is_active        boolean NOT NULL DEFAULT true,
    created_at       timestamptz NOT NULL DEFAULT now(),
    updated_at       timestamptz NOT NULL DEFAULT now(),
    CONSTRAINT coupons_window_ck CHECK (ends_at IS NULL OR ends_at > starts_at),
    CONSTRAINT coupons_percent_ck
        CHECK (type <> 'percent' OR (value > 0 AND value <= 100))
);

-- ---------------------------------------------------------------------------
-- Orders & payments
-- ---------------------------------------------------------------------------

CREATE TABLE orders (
    id               uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    order_number     text NOT NULL UNIQUE,
    user_id          uuid REFERENCES users(id) ON DELETE SET NULL,
    guest_email      citext,
    guest_phone      text,
    guest_token_hash text,
    status           text NOT NULL DEFAULT 'pending'
                     CHECK (status IN (
                         'pending', 'confirmed', 'processing', 'shipped', 'delivered',
                         'cancelled', 'return_requested', 'returned', 'refunded'
                     )),
    payment_status   text NOT NULL DEFAULT 'unpaid'
                     CHECK (payment_status IN (
                         'unpaid', 'paid', 'failed', 'refunded', 'partially_refunded'
                     )),
    payment_provider text CHECK (payment_provider IN ('cod', 'bkash', 'nagad', 'sslcommerz')),
    subtotal         bigint NOT NULL CHECK (subtotal >= 0),
    discount         bigint NOT NULL DEFAULT 0 CHECK (discount >= 0),
    shipping_fee     bigint NOT NULL DEFAULT 0 CHECK (shipping_fee >= 0),
    total            bigint NOT NULL CHECK (total >= 0),
    currency         char(3) NOT NULL DEFAULT 'BDT' CHECK (currency = 'BDT'),
    shipping_address jsonb NOT NULL,
    customer_note    text,
    coupon_id        uuid REFERENCES coupons(id) ON DELETE SET NULL,
    idempotency_key  text UNIQUE,
    placed_at        timestamptz NOT NULL DEFAULT now(),
    cancelled_at     timestamptz,
    delivered_at     timestamptz,
    created_at       timestamptz NOT NULL DEFAULT now(),
    updated_at       timestamptz NOT NULL DEFAULT now(),
    CONSTRAINT orders_total_ck CHECK (total = subtotal - discount + shipping_fee),
    CONSTRAINT orders_discount_ck CHECK (discount <= subtotal),
    CONSTRAINT orders_owner_ck
        CHECK (user_id IS NOT NULL OR (guest_email IS NOT NULL AND guest_phone IS NOT NULL))
);

CREATE UNIQUE INDEX orders_guest_token_key
    ON orders (guest_token_hash) WHERE guest_token_hash IS NOT NULL;
CREATE INDEX orders_user_created_idx ON orders (user_id, created_at DESC);
CREATE INDEX orders_status_created_idx ON orders (status, created_at DESC);
CREATE INDEX orders_placed_idx ON orders (placed_at DESC);

CREATE TABLE order_items (
    id                uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    order_id          uuid NOT NULL REFERENCES orders(id) ON DELETE CASCADE,
    variant_id        uuid REFERENCES product_variants(id) ON DELETE SET NULL,
    product_name      text NOT NULL,
    variant_name      text NOT NULL,
    sku               text NOT NULL,
    quantity          integer NOT NULL CHECK (quantity > 0),
    unit_price        bigint NOT NULL CHECK (unit_price >= 0),
    line_total        bigint NOT NULL CHECK (line_total >= 0),
    batch_allocations jsonb NOT NULL DEFAULT '[]'::jsonb,
    created_at        timestamptz NOT NULL DEFAULT now(),
    CONSTRAINT order_items_line_total_ck CHECK (line_total = unit_price * quantity)
);

CREATE INDEX order_items_order_idx ON order_items (order_id);

CREATE TABLE coupon_redemptions (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    coupon_id       uuid NOT NULL REFERENCES coupons(id) ON DELETE RESTRICT,
    user_id         uuid REFERENCES users(id) ON DELETE SET NULL,
    order_id        uuid NOT NULL REFERENCES orders(id) ON DELETE CASCADE,
    discount_amount bigint NOT NULL CHECK (discount_amount >= 0),
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (coupon_id, order_id)
);

CREATE INDEX coupon_redemptions_coupon_idx ON coupon_redemptions (coupon_id, created_at DESC);
CREATE INDEX coupon_redemptions_user_idx ON coupon_redemptions (user_id, coupon_id);

CREATE TABLE order_status_history (
    id          uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    order_id    uuid NOT NULL REFERENCES orders(id) ON DELETE CASCADE,
    from_status text,
    to_status   text NOT NULL,
    note        text,
    actor_id    uuid REFERENCES users(id) ON DELETE SET NULL,
    created_at  timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX order_status_history_order_idx ON order_status_history (order_id, created_at);

CREATE TABLE payments (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    order_id        uuid NOT NULL REFERENCES orders(id) ON DELETE CASCADE,
    provider        text NOT NULL CHECK (provider IN ('cod', 'bkash', 'nagad', 'sslcommerz')),
    provider_txn_id text,
    amount          bigint NOT NULL CHECK (amount >= 0),
    status          text NOT NULL DEFAULT 'pending'
                    CHECK (status IN (
                        'pending', 'paid', 'failed', 'cancelled', 'refunded', 'partially_refunded'
                    )),
    raw_response    jsonb NOT NULL DEFAULT '{}'::jsonb,
    created_at      timestamptz NOT NULL DEFAULT now(),
    updated_at      timestamptz NOT NULL DEFAULT now()
);

CREATE UNIQUE INDEX payments_provider_txn_key
    ON payments (provider, provider_txn_id) WHERE provider_txn_id IS NOT NULL;
CREATE INDEX payments_order_idx ON payments (order_id, created_at DESC);

CREATE TABLE shipments (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    order_id        uuid NOT NULL REFERENCES orders(id) ON DELETE CASCADE,
    courier         text,
    tracking_number text,
    status          text NOT NULL DEFAULT 'pending'
                    CHECK (status IN ('pending', 'shipped', 'delivered', 'returned')),
    shipped_at      timestamptz,
    delivered_at    timestamptz,
    created_at      timestamptz NOT NULL DEFAULT now(),
    updated_at      timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX shipments_order_idx ON shipments (order_id);
CREATE INDEX shipments_tracking_idx ON shipments (courier, tracking_number);

CREATE TABLE returns (
    id             uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    order_id       uuid NOT NULL REFERENCES orders(id) ON DELETE CASCADE,
    order_item_id  uuid NOT NULL REFERENCES order_items(id) ON DELETE CASCADE,
    quantity       integer NOT NULL CHECK (quantity > 0),
    reason         text NOT NULL,
    status         text NOT NULL DEFAULT 'requested'
                   CHECK (status IN ('requested', 'approved', 'rejected', 'returned', 'refunded')),
    refund_amount  bigint NOT NULL DEFAULT 0 CHECK (refund_amount >= 0),
    admin_note     text,
    created_at     timestamptz NOT NULL DEFAULT now(),
    resolved_at    timestamptz
);

CREATE INDEX returns_order_idx ON returns (order_id);
CREATE INDEX returns_status_idx ON returns (status, created_at);

-- ---------------------------------------------------------------------------
-- Reviews, wishlist, notifications
-- ---------------------------------------------------------------------------

CREATE TABLE reviews (
    id            uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    product_id    uuid NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    user_id       uuid REFERENCES users(id) ON DELETE SET NULL,
    order_item_id uuid NOT NULL UNIQUE REFERENCES order_items(id) ON DELETE RESTRICT,
    rating        smallint NOT NULL CHECK (rating BETWEEN 1 AND 5),
    title         text CHECK (title IS NULL OR char_length(title) <= 100),
    body          text NOT NULL CHECK (char_length(body) BETWEEN 10 AND 2000),
    status        text NOT NULL DEFAULT 'pending'
                  CHECK (status IN ('pending', 'approved', 'rejected')),
    admin_reply   text,
    created_at    timestamptz NOT NULL DEFAULT now(),
    updated_at    timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX reviews_product_status_idx ON reviews (product_id, status, created_at DESC);
CREATE INDEX reviews_user_idx ON reviews (user_id);

CREATE TABLE wishlist_items (
    user_id    uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    product_id uuid NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    created_at timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (user_id, product_id)
);

CREATE TABLE notifications (
    id         uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    user_id    uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    type       text NOT NULL,
    payload    jsonb NOT NULL DEFAULT '{}'::jsonb,
    read_at    timestamptz,
    created_at timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX notifications_user_idx ON notifications (user_id, created_at DESC);

-- ---------------------------------------------------------------------------
-- Content, settings, audit, outbox
-- ---------------------------------------------------------------------------

CREATE TABLE banners (
    id         uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    placement  text NOT NULL,
    title      text NOT NULL,
    image_url  text NOT NULL,
    link_url   text,
    sort_order integer NOT NULL DEFAULT 0,
    starts_at  timestamptz,
    ends_at    timestamptz,
    is_active  boolean NOT NULL DEFAULT true,
    created_at timestamptz NOT NULL DEFAULT now(),
    updated_at timestamptz NOT NULL DEFAULT now(),
    CONSTRAINT banners_window_ck CHECK (ends_at IS NULL OR starts_at IS NULL OR ends_at > starts_at)
);

CREATE INDEX banners_placement_idx ON banners (placement, sort_order) WHERE is_active;

CREATE TABLE pages (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    slug            text NOT NULL UNIQUE CHECK (slug ~ '^[a-z0-9]+(?:-[a-z0-9]+)*$'),
    title           text NOT NULL,
    body_md         text NOT NULL,
    seo_title       text,
    seo_description text,
    is_published    boolean NOT NULL DEFAULT false,
    published_at    timestamptz,
    created_at      timestamptz NOT NULL DEFAULT now(),
    updated_at      timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE faqs (
    id         uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    category   text NOT NULL DEFAULT 'General',
    question   text NOT NULL,
    answer_md  text NOT NULL,
    sort_order integer NOT NULL DEFAULT 0,
    is_active  boolean NOT NULL DEFAULT true,
    created_at timestamptz NOT NULL DEFAULT now(),
    updated_at timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX faqs_category_idx ON faqs (category, sort_order) WHERE is_active;

CREATE TABLE contact_submissions (
    id         uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    name       text NOT NULL,
    email      citext NOT NULL,
    phone      text,
    subject    text NOT NULL,
    message    text NOT NULL,
    ip         inet,
    user_agent text,
    handled_at timestamptz,
    created_at timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX contact_submissions_created_idx ON contact_submissions (created_at DESC);

CREATE TABLE settings (
    key        text PRIMARY KEY,
    value      jsonb NOT NULL,
    type       text NOT NULL CHECK (type IN ('string', 'integer', 'boolean', 'json')),
    updated_by uuid REFERENCES users(id) ON DELETE SET NULL,
    updated_at timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE audit_logs (
    id          uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    actor_id    uuid REFERENCES users(id) ON DELETE SET NULL,
    action      text NOT NULL,
    entity_type text NOT NULL,
    entity_id   text NOT NULL,
    before      jsonb,
    after       jsonb,
    ip          inet,
    user_agent  text,
    created_at  timestamptz NOT NULL DEFAULT now()
);

CREATE INDEX audit_logs_created_idx ON audit_logs (created_at DESC);
CREATE INDEX audit_logs_entity_idx ON audit_logs (entity_type, entity_id);

CREATE TABLE outbox_events (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    event_type      text NOT NULL,
    payload         jsonb NOT NULL DEFAULT '{}'::jsonb,
    status          text NOT NULL DEFAULT 'pending'
                    CHECK (status IN ('pending', 'processing', 'processed', 'failed')),
    attempts        integer NOT NULL DEFAULT 0 CHECK (attempts >= 0),
    next_attempt_at timestamptz NOT NULL DEFAULT now(),
    last_error      text,
    created_at      timestamptz NOT NULL DEFAULT now(),
    processed_at    timestamptz
);

CREATE INDEX outbox_events_due_idx
    ON outbox_events (next_attempt_at) WHERE status IN ('pending', 'failed');

CREATE TABLE idempotency_keys (
    key             text PRIMARY KEY,
    user_id         uuid REFERENCES users(id) ON DELETE CASCADE,
    endpoint        text NOT NULL,
    request_hash    text NOT NULL,
    response_status integer,
    response_body   jsonb,
    created_at      timestamptz NOT NULL DEFAULT now(),
    expires_at      timestamptz NOT NULL DEFAULT (now() + interval '24 hours')
);

CREATE INDEX idempotency_keys_expiry_idx ON idempotency_keys (expires_at);

CREATE TABLE search_synonyms (
    term     citext PRIMARY KEY,
    synonyms text[] NOT NULL DEFAULT '{}'
);

-- Bangladesh address reference data (districts/thanas are seeded later)
CREATE TABLE geo_divisions (
    id      smallint PRIMARY KEY,
    name    text NOT NULL,
    bn_name text NOT NULL
);

CREATE TABLE geo_districts (
    id          smallint PRIMARY KEY,
    division_id smallint NOT NULL REFERENCES geo_divisions(id) ON DELETE RESTRICT,
    name        text NOT NULL,
    bn_name     text NOT NULL
);

CREATE INDEX geo_districts_division_idx ON geo_districts (division_id);

CREATE TABLE geo_thanas (
    id          smallint PRIMARY KEY,
    district_id smallint NOT NULL REFERENCES geo_districts(id) ON DELETE RESTRICT,
    name        text NOT NULL,
    bn_name     text NOT NULL
);

CREATE INDEX geo_thanas_district_idx ON geo_thanas (district_id);

-- ---------------------------------------------------------------------------
-- updated_at triggers
-- ---------------------------------------------------------------------------

CREATE TRIGGER users_set_updated_at BEFORE UPDATE ON users
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER addresses_set_updated_at BEFORE UPDATE ON addresses
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER categories_set_updated_at BEFORE UPDATE ON categories
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER brands_set_updated_at BEFORE UPDATE ON brands
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER products_set_updated_at BEFORE UPDATE ON products
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER product_variants_set_updated_at BEFORE UPDATE ON product_variants
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER carts_set_updated_at BEFORE UPDATE ON carts
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER cart_items_set_updated_at BEFORE UPDATE ON cart_items
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER coupons_set_updated_at BEFORE UPDATE ON coupons
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER orders_set_updated_at BEFORE UPDATE ON orders
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER payments_set_updated_at BEFORE UPDATE ON payments
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER shipments_set_updated_at BEFORE UPDATE ON shipments
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER reviews_set_updated_at BEFORE UPDATE ON reviews
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER banners_set_updated_at BEFORE UPDATE ON banners
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER pages_set_updated_at BEFORE UPDATE ON pages
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();
CREATE TRIGGER faqs_set_updated_at BEFORE UPDATE ON faqs
    FOR EACH ROW EXECUTE FUNCTION set_updated_at();

-- ---------------------------------------------------------------------------
-- Seed data
-- ---------------------------------------------------------------------------

INSERT INTO settings (key, value, type) VALUES
    ('store.name',                 '"Cross Cart"'::jsonb,          'string'),
    ('store.currency',             '"BDT"'::jsonb,                 'string'),
    ('store.default_locale',       '"bn"'::jsonb,                  'string'),
    ('shipping.inside_dhaka_fee',  '8000'::jsonb,                  'integer'),
    ('shipping.outside_dhaka_fee', '12000'::jsonb,                 'integer'),
    ('shipping.free_threshold',    '300000'::jsonb,                'integer'),
    ('returns.window_days',        '7'::jsonb,                     'integer'),
    ('payments.cod_enabled',       'true'::jsonb,                  'boolean'),
    ('payments.bkash_enabled',     'false'::jsonb,                 'boolean'),
    ('payments.nagad_enabled',     'false'::jsonb,                 'boolean'),
    ('payments.sslcommerz_enabled','false'::jsonb,                 'boolean')
ON CONFLICT (key) DO NOTHING;

INSERT INTO geo_divisions (id, name, bn_name) VALUES
    (1, 'Dhaka',      'ঢাকা'),
    (2, 'Chattogram', 'চট্টগ্রাম'),
    (3, 'Rajshahi',   'রাজশাহী'),
    (4, 'Khulna',     'খুলনা'),
    (5, 'Barishal',   'বরিশাল'),
    (6, 'Sylhet',     'সিলেট'),
    (7, 'Rangpur',    'রংপুর'),
    (8, 'Mymensingh', 'ময়মনসিংহ')
ON CONFLICT (id) DO NOTHING;

COMMIT;
