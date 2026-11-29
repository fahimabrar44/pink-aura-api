-- Pink Aura Wellness — Kolkata rebrand, INR pricing and India shipping
-- Run after 0005_remove_hero_offers.sql.

BEGIN;

-- ---------------------------------------------------------------------------
-- Store identity, currency and shipping
-- ---------------------------------------------------------------------------

INSERT INTO settings (key, value, type) VALUES
    ('store.name',                  '"Pink Aura Wellness"'::jsonb, 'string'),
    ('store.currency',              '"INR"'::jsonb,                'string'),
    ('shipping.inside_kolkata_fee', '7900'::jsonb,                 'integer'),
    ('shipping.outside_kolkata_fee','12900'::jsonb,                'integer'),
    ('shipping.free_threshold',     '149900'::jsonb,               'integer'),
    ('payments.upi_enabled',        'false'::jsonb,                'boolean'),
    ('payments.card_enabled',       'false'::jsonb,                'boolean')
ON CONFLICT (key) DO UPDATE
SET value = EXCLUDED.value,
    type = EXCLUDED.type,
    updated_at = now();

DELETE FROM settings
WHERE key IN (
    'shipping.inside_dhaka_fee',
    'shipping.outside_dhaka_fee',
    'payments.bkash_enabled',
    'payments.nagad_enabled',
    'payments.sslcommerz_enabled'
);

-- Existing order numbers move to the Pink Aura prefix.
UPDATE orders
SET order_number = 'PA-' || substr(order_number, 4)
WHERE order_number LIKE 'CC-%';

-- Money is stored as paisa in Indian rupees from this point on.
ALTER TABLE orders DROP CONSTRAINT IF EXISTS orders_currency_check;
UPDATE orders SET currency = 'INR' WHERE currency <> 'INR';
ALTER TABLE orders ALTER COLUMN currency SET DEFAULT 'INR';
ALTER TABLE orders
    ADD CONSTRAINT orders_currency_check CHECK (currency = 'INR');

ALTER TABLE orders DROP CONSTRAINT IF EXISTS orders_payment_provider_check;
ALTER TABLE orders
    ADD CONSTRAINT orders_payment_provider_check
    CHECK (payment_provider IS NULL OR payment_provider IN ('cod', 'upi', 'card'));

-- Accept old +880 test data while all new numbers are canonical +91.
ALTER TABLE users DROP CONSTRAINT IF EXISTS users_phone_format;
ALTER TABLE users
    ADD CONSTRAINT users_phone_format
    CHECK (phone IS NULL OR phone ~ '^(\+91[6-9][0-9]{9}|\+8801[3-9][0-9]{8})$');

ALTER TABLE addresses DROP CONSTRAINT IF EXISTS addresses_phone_check;
ALTER TABLE addresses
    ADD CONSTRAINT addresses_phone_check
    CHECK (phone ~ '^(\+91[6-9][0-9]{9}|\+8801[3-9][0-9]{8})$');

-- ---------------------------------------------------------------------------
-- Storefront copy stored in the database
-- ---------------------------------------------------------------------------

UPDATE banners
SET title = 'Save 10% on your first order',
    subtitle = 'Use code AURA10 at checkout — 10% off orders over ₹999.',
    cta_label = 'Shop now',
    theme = 'clay',
    updated_at = now()
WHERE placement = 'home';

UPDATE pages
SET title = 'Shipping policy',
    body_md = E'# Shipping policy\n\nCarefully packed orders are delivered across India with cash on delivery available.\n\n## Delivery times\n\n- Inside Kolkata: usually 1-2 working days\n- Elsewhere in India: usually 2-5 working days\n- Remote areas or holidays may add 1-2 days\n\n## Delivery charges\n\n- ₹79 inside Kolkata\n- ₹129 elsewhere in India\n- Free delivery across India on orders of ₹1,499 or more\n\n## Tracking and receiving\n\nOnce your order is handed to the courier, tracking details are sent by SMS. Please check that the packaging is intact when receiving. If anything looks wrong, contact us at delivery.',
    seo_description = 'Delivery times, charges and tracking information for Pink Aura Wellness orders across Kolkata and India.',
    updated_at = now()
WHERE slug = 'shipping';

UPDATE pages
SET body_md = E'# Returns and refunds\n\nUnopened and unused products can be returned within 7 days. Your experience matters to us.\n\n## When a return is eligible\n\n- The product is unused, intact and in its original packaging\n- The request is made within 7 days of delivery\n- The wrong, damaged or expired product was delivered\n\n## What cannot be returned\n\n- Opened or used supplements, cosmetics or skincare\n- Certain personal-care products for health and safety reasons\n- Clearance or final-sale items, unless faulty\n\n## Refund process\n\nOur team responds within 1-2 working days. Once the return is received and checked, the refund is issued within 3-7 working days. For cash on delivery, refunds are sent by UPI or bank transfer.',
    seo_description = 'Pink Aura Wellness return eligibility, exclusions and refund timelines.',
    updated_at = now()
WHERE slug = 'returns';

UPDATE faqs
SET answer_md = 'Add products to your cart, open checkout, choose a delivery address and select cash on delivery. You will receive an order number beginning with PA- as soon as the order is accepted.',
    updated_at = now()
WHERE question = 'How do I place an order?';

UPDATE faqs
SET answer_md = 'Delivery is ₹79 inside Kolkata and ₹129 elsewhere in India. Orders of ₹1,499 or more qualify for free delivery across India.',
    updated_at = now()
WHERE question = 'What are the delivery charges?';

UPDATE faqs
SET answer_md = 'Orders inside Kolkata usually arrive in 1-2 working days. Deliveries elsewhere in India usually take 2-5 working days; remote areas or holidays can add 1-2 days.',
    updated_at = now()
WHERE question = 'How long does delivery take?';

UPDATE faqs
SET answer_md = 'Cash on delivery is available now. UPI and card payments are planned but are not enabled yet.',
    updated_at = now()
WHERE question = 'Which payment methods are available?';

COMMIT;
