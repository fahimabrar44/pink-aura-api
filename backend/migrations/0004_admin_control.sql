-- PostgreSQL 16+
--
-- Admin store-control additions: richer promotional banners, public page and
-- storefront copy settings. Additive and idempotent.

BEGIN;

-- ---------------------------------------------------------------------------
-- Promotional banners / offers can now target any storefront placement and
-- carry a subtitle and call-to-action without requiring an image.
-- ---------------------------------------------------------------------------

ALTER TABLE banners
    ADD COLUMN IF NOT EXISTS subtitle text,
    ADD COLUMN IF NOT EXISTS cta_label text,
    ADD COLUMN IF NOT EXISTS theme text NOT NULL DEFAULT 'forest',
    ADD COLUMN IF NOT EXISTS body text;

ALTER TABLE banners
    ALTER COLUMN image_url DROP NOT NULL;

ALTER TABLE banners
    DROP CONSTRAINT IF EXISTS banners_theme_ck;

ALTER TABLE banners
    ADD CONSTRAINT banners_theme_ck
    CHECK (theme IN ('forest', 'clay', 'gold', 'sky', 'cream'));

-- The older seed used a /products link that never existed in the storefront.
UPDATE banners SET link_url = '/shop' WHERE link_url = '/products';

CREATE INDEX IF NOT EXISTS banners_active_window_idx
    ON banners (is_active, starts_at, ends_at, sort_order);

-- ---------------------------------------------------------------------------
-- Editable storefront copy. The value is intentionally an open JSON object so
-- the admin content editor can evolve without a schema migration for every
-- heading. The storefront falls back to its built-in bilingual copy when a
-- field is missing.
-- ---------------------------------------------------------------------------

INSERT INTO settings (key, value, type) VALUES
    ('storefront.home', '{}'::jsonb, 'json')
ON CONFLICT (key) DO NOTHING;

-- ---------------------------------------------------------------------------
-- Helpful admin query indexes
-- ---------------------------------------------------------------------------

CREATE INDEX IF NOT EXISTS pages_admin_updated_idx
    ON pages (updated_at DESC);

CREATE INDEX IF NOT EXISTS banners_admin_updated_idx
    ON banners (updated_at DESC);

CREATE INDEX IF NOT EXISTS reviews_admin_product_idx
    ON reviews (product_id, created_at DESC);

COMMIT;
