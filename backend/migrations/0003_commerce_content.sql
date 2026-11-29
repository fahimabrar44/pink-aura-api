-- Pink Aura Wellness — commerce queue, storefront content and coupon seeds
-- PostgreSQL 16+
--
-- Additive migration: no existing row is deleted or rewritten destructively.
-- All seeds are idempotent.

BEGIN;

-- ---------------------------------------------------------------------------
-- Order numbers: CC-YYMMDD-NNNN. A global sequence keeps the numeric suffix
-- unique across days; the date part is derived when an order is inserted.
-- ---------------------------------------------------------------------------

CREATE SEQUENCE IF NOT EXISTS order_number_seq AS bigint START WITH 1 INCREMENT BY 1;

-- ---------------------------------------------------------------------------
-- Indexes used by carts, checkout, reviews, customer and admin queries
-- ---------------------------------------------------------------------------

CREATE INDEX IF NOT EXISTS cart_items_variant_idx
    ON cart_items (variant_id);

CREATE INDEX IF NOT EXISTS carts_status_idx
    ON carts (status, updated_at DESC);

CREATE INDEX IF NOT EXISTS orders_payment_placed_idx
    ON orders (payment_status, placed_at DESC);

CREATE INDEX IF NOT EXISTS order_items_variant_idx
    ON order_items (variant_id);

CREATE INDEX IF NOT EXISTS coupon_redemptions_order_idx
    ON coupon_redemptions (order_id);

CREATE INDEX IF NOT EXISTS inventory_batches_expiry_all_idx
    ON inventory_batches (expiry_date) WHERE qty_remaining > 0;

CREATE INDEX IF NOT EXISTS reviews_status_created_idx
    ON reviews (status, created_at DESC);

CREATE INDEX IF NOT EXISTS products_sold_idx
    ON products (sold_count DESC) WHERE deleted_at IS NULL;

CREATE INDEX IF NOT EXISTS users_role_created_idx
    ON users (role, created_at DESC) WHERE deleted_at IS NULL;

CREATE INDEX IF NOT EXISTS pages_published_idx
    ON pages (published_at DESC) WHERE is_published;

CREATE INDEX IF NOT EXISTS faqs_active_sort_idx
    ON faqs (sort_order, id) WHERE is_active;

-- ---------------------------------------------------------------------------
-- FAQs (English API copy; the storefront may localize client-side)
-- ---------------------------------------------------------------------------

INSERT INTO faqs (id, category, question, answer_md, sort_order, is_active) VALUES
    (
        '77777777-7777-4777-8777-000000000001',
        'Orders',
        'How do I place an order?',
        'Add products to your cart, open checkout, choose a delivery address and select cash on delivery. You will receive an order number beginning with CC- as soon as the order is accepted.',
        1,
        true
    ),
    (
        '77777777-7777-4777-8777-000000000002',
        'Shipping',
        'What are the delivery charges?',
        'Delivery is INR 79 inside Kolkata and INR 129 elsewhere in India. Orders of INR 1,499 or more qualify for free delivery inside Kolkata.',
        2,
        true
    ),
    (
        '77777777-7777-4777-8777-000000000003',
        'Shipping',
        'How long does delivery take?',
        'Orders inside Kolkata usually arrive in 1-2 working days. Deliveries elsewhere in India usually take 2-4 working days; remote areas or holidays can add 1-2 days.',
        3,
        true
    ),
    (
        '77777777-7777-4777-8777-000000000004',
        'Returns',
        'Can I return a product?',
        'Unopened and unused products can be returned within 7 days of delivery. For health and safety reasons, opened supplements, cosmetics and skincare products cannot be returned unless they arrived damaged or incorrect.',
        4,
        true
    ),
    (
        '77777777-7777-4777-8777-000000000005',
        'Payments',
        'Which payment methods are available?',
        'Cash on delivery is available now. UPI and cards are planned but are not enabled yet.',
        5,
        true
    ),
    (
        '77777777-7777-4777-8777-000000000006',
        'Products',
        'How should I store supplements and skincare?',
        'Keep products in a cool, dry place away from direct sunlight. Follow the storage instructions on the label and check the expiry date before use. Consult a qualified doctor for medical advice.',
        6,
        true
    )
ON CONFLICT (id) DO NOTHING;

-- ---------------------------------------------------------------------------
-- Published content pages
-- ---------------------------------------------------------------------------

INSERT INTO pages (
    id, slug, title, body_md, seo_title, seo_description,
    is_published, published_at
) VALUES
    (
        '88888888-8888-4888-8888-000000000001',
        'shipping',
        'Shipping policy',
        E'# Shipping policy\n\nCarefully packed orders are delivered across India with cash on delivery available.\n\n## Delivery times\n\n- Inside Kolkata: usually 1-2 working days\n- Outside Kolkata: usually 2-4 working days\n- Remote areas or holidays may add 1-2 days\n\n## Delivery charges\n\n- INR 79 inside Kolkata\n- INR 129 outside Kolkata\n- Free delivery inside Kolkata on orders of INR 1,499 or more\n\n## Tracking and receiving\n\nOnce your order is handed to the courier, tracking details are sent by SMS. Please check that the packaging is intact when receiving. If anything looks wrong, contact us at delivery.',
        'Shipping policy',
        'Delivery times, charges and tracking information for Pink Aura Wellness orders.',
        true,
        now()
    ),
    (
        '88888888-8888-4888-8888-000000000002',
        'returns',
        'Returns and refunds',
        E'# Returns and refunds\n\nUnopened and unused products can be returned within 7 days. Your experience matters to us.\n\n## When a return is eligible\n\n- The product is unused, intact and in its original packaging\n- The request is made within 7 days of delivery\n- The wrong, damaged or expired product was delivered\n\n## What cannot be returned\n\n- Opened or used supplements, cosmetics or skincare\n- Certain personal-care products for health and safety reasons\n- Clearance or final-sale items, unless faulty\n\n## Refund process\n\nOur team responds within 1-2 working days. Once the return is received and checked, the refund is issued within 3-7 working days. For cash on delivery, refunds are sent by UPI or bank transfer.',
        'Returns and refunds',
        'Pink Aura Wellness return eligibility, exclusions and refund timelines.',
        true,
        now()
    ),
    (
        '88888888-8888-4888-8888-000000000003',
        'privacy',
        'Privacy policy',
        E'# Privacy policy\n\nA clear summary of what personal information we collect, how we use it and how we protect it.\n\n## What we collect\n\n- Name, email, phone number and delivery address\n- Order, payment method and delivery details\n- General device, browser and site-usage information\n\n## How we use it\n\n- To process orders, deliver products and support you\n- For order updates, security and fraud prevention\n- To send offers and product news when you opt in\n\n## Sharing and security\n\nWe share only the information needed for delivery with couriers or payment partners. Passwords are never stored in plain text; they are hashed with Argon2id. Access tokens are short-lived and refresh tokens live only in HttpOnly cookies.\n\n## Your choices\n\n- Request access, correction or deletion of your data\n- Unsubscribe from marketing email at any time\n- Contact us with any privacy-related question.',
        'Privacy policy',
        'How Pink Aura Wellness collects, uses and protects personal information.',
        true,
        now()
    )
ON CONFLICT (slug) DO NOTHING;

-- ---------------------------------------------------------------------------
-- Home banners (placeholder artwork is intentional)
-- ---------------------------------------------------------------------------

INSERT INTO banners (
    id, placement, title, image_url, link_url, sort_order,
    starts_at, ends_at, is_active
) VALUES
    (
        '99999999-9999-4999-8999-000000000001',
        'home',
        'Everyday wellness, considered',
        '/images/placeholder.jpg',
        '/products',
        1,
        now() - interval '1 day',
        now() + interval '365 days',
        true
    ),
    (
        '99999999-9999-4999-8999-000000000002',
        'home',
        'Glow up your routine',
        '/images/placeholder.jpg',
        '/categories/skincare',
        2,
        now() - interval '1 day',
        now() + interval '365 days',
        true
    ),
    (
        '99999999-9999-4999-8999-000000000003',
        'home',
        'Save 10% on your first order',
        '/images/placeholder.jpg',
        '/products',
        3,
        now() - interval '1 day',
        now() + interval '365 days',
        true
    )
ON CONFLICT (id) DO NOTHING;

-- ---------------------------------------------------------------------------
-- Welcome coupon: only seeded when the table is still empty
-- ---------------------------------------------------------------------------

INSERT INTO coupons (
    code, description, type, value, min_order, max_discount,
    starts_at, ends_at, usage_limit, per_user_limit, first_order_only, is_active
)
SELECT
    'WELCOME10',
    '10% off a first order of INR 999 or more',
    'percent',
    10,
    100000,
    50000,
    now() - interval '1 day',
    now() + interval '365 days',
    1000,
    1,
    true,
    true
WHERE NOT EXISTS (SELECT 1 FROM coupons)
ON CONFLICT (code) DO NOTHING;

COMMIT;
