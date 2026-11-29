-- Pink Aura Wellness — auth/contact flexibility and catalog display fields
-- PostgreSQL 16+
--
-- This migration is additive. It keeps all existing rows and seeds the
-- storefront demo catalogue with deterministic identifiers.

BEGIN;

-- ---------------------------------------------------------------------------
-- Users: email becomes optional, phone-only accounts are allowed
-- ---------------------------------------------------------------------------

ALTER TABLE users ALTER COLUMN email DROP NOT NULL;
ALTER TABLE users ADD COLUMN IF NOT EXISTS phone_verified_at timestamptz;

DO $$
BEGIN
    IF NOT EXISTS (
        SELECT 1
        FROM pg_constraint
        WHERE conname = 'users_contact_required'
          AND conrelid = 'users'::regclass
    ) THEN
        ALTER TABLE users
            ADD CONSTRAINT users_contact_required
            CHECK (email IS NOT NULL OR phone IS NOT NULL);
    END IF;
END
$$;

-- ---------------------------------------------------------------------------
-- Categories: localized copy
-- ---------------------------------------------------------------------------

ALTER TABLE categories
    ADD COLUMN IF NOT EXISTS name_bn text,
    ADD COLUMN IF NOT EXISTS name_en text,
    ADD COLUMN IF NOT EXISTS description_bn text,
    ADD COLUMN IF NOT EXISTS description_en text;

UPDATE categories
SET name_bn = COALESCE(name_bn, name),
    name_en = COALESCE(name_en, name)
WHERE name_bn IS NULL OR name_en IS NULL;

UPDATE categories
SET description_bn = COALESCE(description_bn, description),
    description_en = COALESCE(description_en, description)
WHERE description_bn IS NULL OR description_en IS NULL;

-- ---------------------------------------------------------------------------
-- Products: localized copy and storefront presentation fields
-- ---------------------------------------------------------------------------

ALTER TABLE products
    ADD COLUMN IF NOT EXISTS name_bn text,
    ADD COLUMN IF NOT EXISTS name_en text,
    ADD COLUMN IF NOT EXISTS short_description_bn text,
    ADD COLUMN IF NOT EXISTS short_description_en text,
    ADD COLUMN IF NOT EXISTS description_bn text,
    ADD COLUMN IF NOT EXISTS description_en text,
    ADD COLUMN IF NOT EXISTS size_bn text,
    ADD COLUMN IF NOT EXISTS size_en text,
    ADD COLUMN IF NOT EXISTS pack_label text,
    ADD COLUMN IF NOT EXISTS tone text,
    ADD COLUMN IF NOT EXISTS kind text,
    ADD COLUMN IF NOT EXISTS badge text,
    ADD COLUMN IF NOT EXISTS highlights jsonb NOT NULL DEFAULT '{}'::jsonb;

UPDATE products
SET name_bn = COALESCE(name_bn, name),
    name_en = COALESCE(name_en, name),
    short_description_bn = COALESCE(short_description_bn, short_description),
    short_description_en = COALESCE(short_description_en, short_description),
    description_bn = COALESCE(description_bn, description_md),
    description_en = COALESCE(description_en, description_md)
WHERE name_bn IS NULL
   OR name_en IS NULL
   OR short_description_bn IS NULL
   OR short_description_en IS NULL
   OR description_bn IS NULL
   OR description_en IS NULL;

-- ---------------------------------------------------------------------------
-- Newsletter
-- ---------------------------------------------------------------------------

CREATE TABLE IF NOT EXISTS newsletter_subscribers (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    email           citext NOT NULL UNIQUE,
    locale          text NOT NULL DEFAULT 'bn' CHECK (locale IN ('bn', 'en')),
    created_at      timestamptz NOT NULL DEFAULT now(),
    unsubscribed_at timestamptz
);

-- ---------------------------------------------------------------------------
-- Demo catalogue: categories
-- ---------------------------------------------------------------------------

INSERT INTO categories (
    id, name, slug, description,
    name_bn, name_en, description_bn, description_en,
    sort_order, is_active
) VALUES
    (
        '11111111-1111-4111-8111-000000000001',
        'Supplements',
        'supplements',
        'Vitamins, minerals and daily nutrition',
        $bn$সাপ্লিমেন্ট$bn$,
        'Supplements',
        $bn$ভিটামিন, মিনারেল ও দৈনন্দিন পুষ্টি$bn$,
        'Vitamins, minerals and daily nutrition',
        1,
        true
    ),
    (
        '11111111-1111-4111-8111-000000000002',
        'Skincare',
        'skincare',
        'Serums, cleansers and glow-boosting care',
        $bn$স্কিনকেয়ার$bn$,
        'Skincare',
        $bn$সিরাম, ক্লিনজার ও গ্লো-বুস্টিং যত্ন$bn$,
        'Serums, cleansers and glow-boosting care',
        2,
        true
    ),
    (
        '11111111-1111-4111-8111-000000000003',
        'Haircare',
        'haircare',
        'Growth support and flake-free care',
        $bn$হেয়ারকেয়ার$bn$,
        'Haircare',
        $bn$চুলের বৃদ্ধি ও খুশকিমুক্ত যত্ন$bn$,
        'Growth support and flake-free care',
        3,
        true
    ),
    (
        '11111111-1111-4111-8111-000000000004',
        'Wellness',
        'wellness',
        'Sleep, stress and whole-body wellbeing',
        $bn$ওয়েলনেস$bn$,
        'Wellness',
        $bn$ঘুম, স্ট্রেস ও সামগ্রিক সুস্থতা$bn$,
        'Sleep, stress and whole-body wellbeing',
        4,
        true
    )
ON CONFLICT DO NOTHING;

-- ---------------------------------------------------------------------------
-- Demo catalogue: products
-- ---------------------------------------------------------------------------

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000001',
    c.id,
    'Vitamin D3 + K2',
    'vitamin-d3-k2',
    'CC-D3K2',
    'Daily support for bones and immunity',
    $en$A considered blend of highly absorbable vitamin D3 (2000 IU) and vitamin K2 (MK-7). Supports bone health, immune function and proper calcium utilization. Suspended in olive oil for easy absorption.$en$,
    'active',
    true,
    125000,
    150000,
    $bn$ভিটামিন ডি৩ + কে২$bn$,
    'Vitamin D3 + K2',
    $bn$হাড় ও ইমিউন সাপোর্টের জন্য দৈনিক ডোজ$bn$,
    'Daily support for bones and immunity',
    $bn$উচ্চ শোষণযোগ্য ভিটামিন ডি৩ (২০০০ IU) এবং ভিটামিন কে২ (MK-7)-এর সমন্বয়। হাড়ের স্বাস্থ্য, ইমিউন সিস্টেম এবং ক্যালসিয়ামের সঠিক ব্যবহারে সহায়তা করে। অলিভ অয়েল বেসে তৈরি, তাই সহজে শোষিত হয়।$bn$,
    $en$A considered blend of highly absorbable vitamin D3 (2000 IU) and vitamin K2 (MK-7). Supports bone health, immune function and proper calcium utilization. Suspended in olive oil for easy absorption.$en$,
    $bn$৬০টি সফটজেল$bn$,
    '60 softgels',
    'VITAMIN D3 + K2',
    'amber',
    'bottle',
    'bestseller',
    $hl${
        "bn": [
            "হাড় ও দাঁতের সুস্থতায় সহায়ক",
            "ইমিউন সিস্টেম সাপোর্ট",
            "সহজ শোষণের জন্য অলিভ অয়েল বেস",
            "প্রতিদিন এক ক্যাপসুল"
        ],
        "en": [
            "Supports bone and dental health",
            "Immune system support",
            "Olive oil base for easy absorption",
            "One softgel a day"
        ]
    }$hl$::jsonb,
    4.90,
    214
FROM categories c
WHERE c.slug = 'supplements'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000002',
    c.id,
    'Omega-3 Fish Oil',
    'omega-3-fish-oil',
    'CC-OM3',
    'Heart, brain and joint support',
    $en$1000mg of fish oil per softgel, delivering 180mg EPA and 120mg DHA. Supports heart and brain health and everyday joint comfort. Purified and mercury-tested.$en$,
    'active',
    true,
    145000,
    NULL,
    $bn$ওমেগা-৩ ফিশ অয়েল$bn$,
    'Omega-3 Fish Oil',
    $bn$হার্ট, ব্রেইন ও জয়েন্ট সাপোর্ট$bn$,
    'Heart, brain and joint support',
    $bn$প্রতিটি সফটজেলে ১০০০mg ফিশ অয়েল, যার মধ্যে ১৮০mg EPA ও ১২০mg DHA রয়েছে। হার্ট ও ব্রেইনের স্বাস্থ্য এবং জয়েন্টের আরামে সহায়তা করে। মার্কারি-টেস্টেড ও পিউরিফায়েড।$bn$,
    $en$1000mg of fish oil per softgel, delivering 180mg EPA and 120mg DHA. Supports heart and brain health and everyday joint comfort. Purified and mercury-tested.$en$,
    $bn$৬০টি সফটজেল$bn$,
    '60 softgels',
    'OMEGA-3 1000',
    'sage',
    'bottle',
    NULL,
    $hl${
        "bn": [
            "১৮০mg EPA ও ১২০mg DHA প্রতি ক্যাপসুলে",
            "হার্ট ও ব্রেইনের স্বাস্থ্য সাপোর্ট",
            "মার্কারি-টেস্টেড, পিউরিফায়েড অয়েল",
            "মাছের গন্ধ কমাতে এন্টারিক কোটিং"
        ],
        "en": [
            "180mg EPA and 120mg DHA per softgel",
            "Supports heart and brain health",
            "Purified, mercury-tested oil",
            "Enteric coated to reduce fishy aftertaste"
        ]
    }$hl$::jsonb,
    4.80,
    178
FROM categories c
WHERE c.slug = 'supplements'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000003',
    c.id,
    'Magnesium Glycinate',
    'magnesium-glycinate',
    'CC-MAG',
    'Support for calmer sleep and rested muscles',
    $en$Highly bioavailable magnesium glycinate, 400mg per serving. Supports muscle recovery, normal nervous system function and calmer sleep. A gentle form for sensitive stomachs.$en$,
    'active',
    false,
    99000,
    NULL,
    $bn$ম্যাগনেসিয়াম গ্লাইসিনেট$bn$,
    'Magnesium Glycinate',
    $bn$শান্ত ঘুম ও পেশির বিশ্রামে সহায়ক$bn$,
    'Support for calmer sleep and rested muscles',
    $bn$উচ্চ বায়োঅ্যাভেইলেবিলিটির ম্যাগনেসিয়াম গ্লাইসিনেট, প্রতি সার্ভিংয়ে ৪০০mg। পেশির বিশ্রাম, স্নায়বিক স্বাভাবিক কার্যক্রম এবং শান্ত ঘুমে সহায়তা করে। পেটের জন্য কোমল ফর্ম।$bn$,
    $en$Highly bioavailable magnesium glycinate, 400mg per serving. Supports muscle recovery, normal nervous system function and calmer sleep. A gentle form for sensitive stomachs.$en$,
    $bn$৯০টি ক্যাপসুল$bn$,
    '90 capsules',
    'MAGNESIUM',
    'sky',
    'jar',
    'new',
    $hl${
        "bn": [
            "প্রতি সার্ভিংয়ে ৪০০mg ম্যাগনেসিয়াম",
            "পেশি ও স্নায়ুর স্বাভাবিক কার্যক্রম",
            "ঘুমের রুটিনে সহায়ক",
            "পেটের জন্য কোমল গ্লাইসিনেট ফর্ম"
        ],
        "en": [
            "400mg magnesium per serving",
            "Supports normal muscle and nerve function",
            "Fits into your evening wind-down routine",
            "Gentle glycinate form for sensitive stomachs"
        ]
    }$hl$::jsonb,
    4.70,
    96
FROM categories c
WHERE c.slug = 'supplements'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000004',
    c.id,
    'Daily Multivitamin',
    'daily-multivitamin',
    'CC-MULTI',
    '23 essential vitamins and minerals, daily',
    $en$A balanced blend of 23 vitamins and minerals for busy days. With B-complex, vitamins C and D, zinc and selenium—one daily dose of comprehensive nutritional support.$en$,
    'active',
    true,
    85000,
    99000,
    $bn$ডেইলি মাল্টিভিটামিন$bn$,
    'Daily Multivitamin',
    $bn$প্রতিদিনের ২৩টি ভিটামিন ও মিনারেল$bn$,
    '23 essential vitamins and minerals, daily',
    $bn$ব্যস্ত দিনের ঘাটতি পূরণে ২৩টি ভিটামিন ও মিনারেলের ভারসাম্যপূর্ণ মিশ্রণ। ভিটামিন বি-কমপ্লেক্স, ভিটামিন সি, ডি, জিংক ও সেলেনিয়ামসহ দৈনিক এক ডোজে সম্পূর্ণ পুষ্টি সাপোর্ট।$bn$,
    $en$A balanced blend of 23 vitamins and minerals for busy days. With B-complex, vitamins C and D, zinc and selenium—one daily dose of comprehensive nutritional support.$en$,
    $bn$৬০টি ট্যাবলেট$bn$,
    '60 tablets',
    'DAILY 23',
    'amber',
    'jar',
    'bestseller',
    $hl${
        "bn": [
            "২৩টি প্রয়োজনীয় ভিটামিন ও মিনারেল",
            "ব্যস্ত দিনের পুষ্টি ঘাটতি পূরণে",
            "ভিটামিন বি-কমপ্লেক্স ও জিংক",
            "দৈনিক এক ট্যাবলেট"
        ],
        "en": [
            "23 essential vitamins and minerals",
            "Helps fill nutritional gaps on busy days",
            "With B-complex and zinc",
            "Just one tablet a day"
        ]
    }$hl$::jsonb,
    4.80,
    302
FROM categories c
WHERE c.slug = 'supplements'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000005',
    c.id,
    'Hyaluronic Glow Serum',
    'hyaluronic-glow-serum',
    'CC-HA',
    '24-hour hydration for soft, luminous skin',
    $en$A lightweight formula with three molecular weights of hyaluronic acid plus pro-vitamin B5. Absorbs quickly to deliver lasting hydration, visibly smooth texture and a healthy glow. Suitable for all skin types.$en$,
    'active',
    true,
    115000,
    135000,
    $bn$হায়ালুরোনিক গ্লো সিরাম$bn$,
    'Hyaluronic Glow Serum',
    $bn$২৪ ঘণ্টার হাইড্রেশন, নরম ও দীপ্তিময় ত্বক$bn$,
    '24-hour hydration for soft, luminous skin',
    $bn$তিনটি মলিক্যুলার ওয়েটের হায়ালুরোনিক অ্যাসিড ও প্রো-ভিটামিন বি৫-এর হালকা ফর্মুলা। ত্বকে দ্রুত শোষিত হয়ে দীর্ঘস্থায়ী আর্দ্রতা দেয়, রোমকূপ মসৃণ দেখায় এবং গ্লো বাড়ায়। সব ধরনের ত্বকের জন্য উপযোগী।$bn$,
    $en$A lightweight formula with three molecular weights of hyaluronic acid plus pro-vitamin B5. Absorbs quickly to deliver lasting hydration, visibly smooth texture and a healthy glow. Suitable for all skin types.$en$,
    $bn$৩০ মিলি$bn$,
    '30 ml',
    'HYALURONIC GLOW',
    'rose',
    'dropper',
    'bestseller',
    $hl${
        "bn": [
            "৩ ধরনের হায়ালুরোনিক অ্যাসিড",
            "২৪ ঘণ্টার আর্দ্রতা",
            "প্রো-ভিটামিন বি৫ দিয়ে ত্বক শান্ত রাখে",
            "অয়েল-ফ্রি, নন-স্টিকি ফিনিশ"
        ],
        "en": [
            "3 molecular weights of hyaluronic acid",
            "Up to 24 hours of hydration",
            "Pro-vitamin B5 helps calm the skin",
            "Oil-free, non-sticky finish"
        ]
    }$hl$::jsonb,
    4.90,
    156
FROM categories c
WHERE c.slug = 'skincare'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000006',
    c.id,
    'Vitamin C 15% Serum',
    'vitamin-c-serum',
    'CC-VITC',
    'For brighter skin and visibly faded dark spots',
    $en$15% stable vitamin C derivative paired with ferulic acid and vitamin E. Helps brighten the complexion, visibly fade dark spots and defend against free radicals.$en$,
    'active',
    false,
    129000,
    NULL,
    $bn$ভিটামিন সি ১৫% সিরাম$bn$,
    'Vitamin C 15% Serum',
    $bn$উজ্জ্বল ত্বক ও দাগ কমাতে$bn$,
    'For brighter skin and visibly faded dark spots',
    $bn$১৫% স্টেবল ভিটামিন সি ডেরিভেটিভ, ফেরুলিক অ্যাসিড ও ভিটামিন ই-এর সমন্বয়। ত্বকের উজ্জ্বলতা বাড়াতে, ডার্ক স্পট কমাতে এবং ফ্রি র‍্যাডিক্যাল থেকে সুরক্ষায় সহায়তা করে।$bn$,
    $en$15% stable vitamin C derivative paired with ferulic acid and vitamin E. Helps brighten the complexion, visibly fade dark spots and defend against free radicals.$en$,
    $bn$৩০ মিলি$bn$,
    '30 ml',
    'VITAMIN C 15',
    'amber',
    'dropper',
    'new',
    $hl${
        "bn": [
            "১৫% স্টেবল ভিটামিন সি",
            "ফেরুলিক অ্যাসিড ও ভিটামিন ই",
            "ডার্ক স্পট কমাতে সহায়ক",
            "সকালের স্কিনকেয়ার রুটিনের জন্য"
        ],
        "en": [
            "15% stable vitamin C",
            "With ferulic acid and vitamin E",
            "Helps fade the look of dark spots",
            "Made for your morning routine"
        ]
    }$hl$::jsonb,
    4.80,
    122
FROM categories c
WHERE c.slug = 'skincare'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000007',
    c.id,
    'Marine Collagen Peptides',
    'marine-collagen-peptides',
    'CC-COLL',
    'Daily collagen for skin, hair and nails',
    $en$Type 1 marine collagen peptides, 10g per serving. Dissolves easily and stays taste-free, so it fits into your morning coffee or smoothie. Supports skin elasticity, hair and nail health.$en$,
    'active',
    false,
    189000,
    NULL,
    $bn$মেরিন কোলাজেন পেপটাইড$bn$,
    'Marine Collagen Peptides',
    $bn$ত্বক, চুল ও নখের জন্য দৈনিক কোলাজেন$bn$,
    'Daily collagen for skin, hair and nails',
    $bn$টাইপ ১ মেরিন কোলাজেন পেপটাইড, প্রতি সার্ভিংয়ে ১০g। সহজে মেশে এবং স্বাদহীন, তাই সকালের কফি বা স্মুদিতেও যোগ করা যায়। ত্বকের স্থিতিস্থাপকতা, চুল ও নখের স্বাস্থ্যে সহায়তা করে।$bn$,
    $en$Type 1 marine collagen peptides, 10g per serving. Dissolves easily and stays taste-free, so it fits into your morning coffee or smoothie. Supports skin elasticity, hair and nail health.$en$,
    $bn$২০০ গ্রাম পাউডার$bn$,
    '200 g powder',
    'MARINE COLLAGEN',
    'rose',
    'pouch',
    NULL,
    $hl${
        "bn": [
            "প্রতি সার্ভিংয়ে ১০g টাইপ ১ কোলাজেন",
            "স্বাদহীন ও সহজে মেশে",
            "ত্বকের স্থিতিস্থাপকতায় সহায়ক",
            "কফি বা স্মুদিতে যোগ করার জন্য উপযোগী"
        ],
        "en": [
            "10g type 1 collagen per serving",
            "Tasteless and dissolves easily",
            "Supports skin elasticity",
            "Easy to add to coffee or smoothies"
        ]
    }$hl$::jsonb,
    4.70,
    88
FROM categories c
WHERE c.slug = 'wellness'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000008',
    c.id,
    'Biotin Hair Growth Oil',
    'biotin-hair-oil',
    'CC-BIOTIN',
    'Care for thicker-looking hair and a healthy scalp',
    $en$A lightweight blend of biotin, rosemary and black seed oil. Massage into the scalp to support circulation and leave hair looking nourished and healthy. Use on a dry scalp, not wet hair.$en$,
    'active',
    false,
    75000,
    NULL,
    $bn$বায়োটিন হেয়ার গ্রোথ অয়েল$bn$,
    'Biotin Hair Growth Oil',
    $bn$চুলের ঘনত্ব ও স্বাস্থ্যকর স্ক্যাল্পের যত্ন$bn$,
    'Care for thicker-looking hair and a healthy scalp',
    $bn$বায়োটিন, রোজমেরি ও কালো জিরার তেলের হালকা মিশ্রণ। মাথার ত্বকে মালিশ করে রক্তসঞ্চালনে সহায়তা করতে এবং চুলকে পুষ্ট ও স্বাস্থ্যকর দেখাতে ব্যবহার করুন। ভেজা চুলে নয়, শুকনো স্ক্যাল্পে ব্যবহার করুন।$bn$,
    $en$A lightweight blend of biotin, rosemary and black seed oil. Massage into the scalp to support circulation and leave hair looking nourished and healthy. Use on a dry scalp, not wet hair.$en$,
    $bn$১০০ মিলি$bn$,
    '100 ml',
    'BIOTIN HAIR OIL',
    'sage',
    'bottle',
    NULL,
    $hl${
        "bn": [
            "বায়োটিন, রোজমেরি ও কালো জিরা",
            "স্ক্যাল্পে পুষ্টি যোগাতে সহায়ক",
            "নন-গ্রিজি হালকা ফর্মুলা",
            "সপ্তাহে ২–৩ বার ব্যবহারের জন্য"
        ],
        "en": [
            "Biotin, rosemary and black seed oil",
            "Helps nourish the scalp",
            "Lightweight, non-greasy formula",
            "Made for 2–3 uses a week"
        ]
    }$hl$::jsonb,
    4.60,
    64
FROM categories c
WHERE c.slug = 'haircare'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000009',
    c.id,
    'Niacinamide Gentle Cleanser',
    'niacinamide-gentle-cleanser',
    'CC-CLEAN',
    'Cleanses without stripping your skin barrier',
    $en$A gentle cleanser with 5% niacinamide, ceramides and oat extract. Lifts excess oil and impurities while respecting your skin's natural moisture barrier. Gentle enough for morning and night.$en$,
    'active',
    false,
    69000,
    NULL,
    $bn$নিয়াসিনামাইড জেন্টল ক্লিনজার$bn$,
    'Niacinamide Gentle Cleanser',
    $bn$ত্বকের প্রাকৃতিক ব্ল্যান্ড না নষ্ট করেই পরিষ্কার$bn$,
    'Cleanses without stripping your skin barrier',
    $bn$৫% নিয়াসিনামাইড, সিরামাইড ও ওটস এক্সট্র্যাক্টযুক্ত কোমল ক্লিনজার। অতিরিক্ত তেল ও দূষণ সরিয়ে ত্বককে পরিষ্কার রাখে, একইসাথে ত্বকের প্রাকৃতিক আর্দ্রতা রক্ষা করে। প্রতিদিন সকাল ও রাতে ব্যবহারযোগ্য।$bn$,
    $en$A gentle cleanser with 5% niacinamide, ceramides and oat extract. Lifts excess oil and impurities while respecting your skin's natural moisture barrier. Gentle enough for morning and night.$en$,
    $bn$১৫০ মিলি$bn$,
    '150 ml',
    'GENTLE CLEANSER',
    'sky',
    'tube',
    NULL,
    $hl${
        "bn": [
            "৫% নিয়াসিনামাইড",
            "সিরামাইড ও ওটস এক্সট্র্যাক্ট",
            "ত্বকের আর্দ্রতা রক্ষা করে",
            "সালফেট-ফ্রি ফর্মুলা"
        ],
        "en": [
            "5% niacinamide",
            "Ceramides and oat extract",
            "Helps protect the moisture barrier",
            "Sulfate-free formula"
        ]
    }$hl$::jsonb,
    4.70,
    143
FROM categories c
WHERE c.slug = 'skincare'
ON CONFLICT DO NOTHING;

INSERT INTO products (
    id, category_id, name, slug, sku_base,
    short_description, description_md, status, is_featured,
    price, compare_at_price,
    name_bn, name_en, short_description_bn, short_description_en,
    description_bn, description_en, size_bn, size_en,
    pack_label, tone, kind, badge, highlights, avg_rating, review_count
)
SELECT
    '22222222-2222-4222-8222-000000000010',
    c.id,
    'Ashwagandha KSM-66',
    'ashwagandha-ksm-66',
    'CC-ASH',
    'Support for stress balance and better sleep',
    $en$Full-spectrum KSM-66 ashwagandha root extract, 600mg per serving. Supports the body's response to everyday stress, calmer sleep and a balanced mood. A tested, root-only formula.$en$,
    'active',
    false,
    95000,
    NULL,
    $bn$অশ্বগন্ধা KSM-66$bn$,
    'Ashwagandha KSM-66',
    $bn$স্ট্রেস ও ঘুমের ভারসাম্যে সহায়ক$bn$,
    'Support for stress balance and better sleep',
    $bn$সর্বোচ্চ ঘনত্বের KSM-66 অশ্বগন্ধা রুট এক্সট্র্যাক্ট, প্রতি সার্ভিংয়ে ৬০০mg। দৈনন্দিন স্ট্রেস মোকাবিলা, শান্ত ঘুম এবং মানসিক ভারসাম্যে সহায়তা করে। পরীক্ষিত, রুট-অনলি ফর্মুলা।$bn$,
    $en$Full-spectrum KSM-66 ashwagandha root extract, 600mg per serving. Supports the body's response to everyday stress, calmer sleep and a balanced mood. A tested, root-only formula.$en$,
    $bn$৬০টি ক্যাপসুল$bn$,
    '60 capsules',
    'ASHWAGANDHA',
    'lavender',
    'jar',
    'bestseller',
    $hl${
        "bn": [
            "প্রতি সার্ভিংয়ে ৬০০mg KSM-66",
            "স্ট্রেস মোকাবিলায় সহায়ক",
            "ঘুম ও মেজাজের ভারসাম্যে",
            "রুট-অনলি, পরীক্ষিত ফর্মুলা"
        ],
        "en": [
            "600mg KSM-66 per serving",
            "Helps the body adapt to everyday stress",
            "Supports sleep and mood balance",
            "Root-only, tested formula"
        ]
    }$hl$::jsonb,
    4.80,
    119
FROM categories c
WHERE c.slug = 'wellness'
ON CONFLICT DO NOTHING;

-- ---------------------------------------------------------------------------
-- Demo catalogue: one default variant and one batch per product
-- ---------------------------------------------------------------------------

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000001', p.id,
       COALESCE(p.size_en, p.name), 'CC-D3K2-060', p.price, p.compare_at_price, 80,
       '{"size": "60 softgels"}'::jsonb
FROM products p WHERE p.slug = 'vitamin-d3-k2'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000002', p.id,
       COALESCE(p.size_en, p.name), 'CC-OM3-060', p.price, p.compare_at_price, 90,
       '{"size": "60 softgels"}'::jsonb
FROM products p WHERE p.slug = 'omega-3-fish-oil'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000003', p.id,
       COALESCE(p.size_en, p.name), 'CC-MAG-090', p.price, p.compare_at_price, 120,
       '{"size": "90 capsules"}'::jsonb
FROM products p WHERE p.slug = 'magnesium-glycinate'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000004', p.id,
       COALESCE(p.size_en, p.name), 'CC-MULTI-060', p.price, p.compare_at_price, 100,
       '{"size": "60 tablets"}'::jsonb
FROM products p WHERE p.slug = 'daily-multivitamin'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000005', p.id,
       COALESCE(p.size_en, p.name), 'CC-HA-030', p.price, p.compare_at_price, 50,
       '{"size": "30 ml"}'::jsonb
FROM products p WHERE p.slug = 'hyaluronic-glow-serum'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000006', p.id,
       COALESCE(p.size_en, p.name), 'CC-VITC-030', p.price, p.compare_at_price, 50,
       '{"size": "30 ml"}'::jsonb
FROM products p WHERE p.slug = 'vitamin-c-serum'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000007', p.id,
       COALESCE(p.size_en, p.name), 'CC-COLL-200', p.price, p.compare_at_price, 220,
       '{"size": "200 g powder"}'::jsonb
FROM products p WHERE p.slug = 'marine-collagen-peptides'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000008', p.id,
       COALESCE(p.size_en, p.name), 'CC-BIOTIN-100', p.price, p.compare_at_price, 120,
       '{"size": "100 ml"}'::jsonb
FROM products p WHERE p.slug = 'biotin-hair-oil'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000009', p.id,
       COALESCE(p.size_en, p.name), 'CC-CLEAN-150', p.price, p.compare_at_price, 170,
       '{"size": "150 ml"}'::jsonb
FROM products p WHERE p.slug = 'niacinamide-gentle-cleanser'
ON CONFLICT DO NOTHING;

INSERT INTO product_variants (
    id, product_id, name, sku, price, compare_at_price, weight_g, attributes
)
SELECT '33333333-3333-4333-8333-000000000010', p.id,
       COALESCE(p.size_en, p.name), 'CC-ASH-060', p.price, p.compare_at_price, 90,
       '{"size": "60 capsules"}'::jsonb
FROM products p WHERE p.slug = 'ashwagandha-ksm-66'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000001', v.id, 'BATCH-D3K2-01',
       (CURRENT_DATE - INTERVAL '30 days')::date,
       (CURRENT_DATE + INTERVAL '540 days')::date,
       120, 120
FROM product_variants v WHERE v.sku = 'CC-D3K2-060'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000002', v.id, 'BATCH-OM3-01',
       (CURRENT_DATE - INTERVAL '45 days')::date,
       (CURRENT_DATE + INTERVAL '540 days')::date,
       120, 120
FROM product_variants v WHERE v.sku = 'CC-OM3-060'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000003', v.id, 'BATCH-MAG-01',
       (CURRENT_DATE - INTERVAL '20 days')::date,
       (CURRENT_DATE + INTERVAL '720 days')::date,
       90, 90
FROM product_variants v WHERE v.sku = 'CC-MAG-090'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000004', v.id, 'BATCH-MULTI-01',
       (CURRENT_DATE - INTERVAL '15 days')::date,
       (CURRENT_DATE + INTERVAL '720 days')::date,
       150, 150
FROM product_variants v WHERE v.sku = 'CC-MULTI-060'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000005', v.id, 'BATCH-HA-01',
       (CURRENT_DATE - INTERVAL '10 days')::date,
       (CURRENT_DATE + INTERVAL '540 days')::date,
       80, 80
FROM product_variants v WHERE v.sku = 'CC-HA-030'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000006', v.id, 'BATCH-VITC-01',
       (CURRENT_DATE - INTERVAL '10 days')::date,
       (CURRENT_DATE + INTERVAL '540 days')::date,
       80, 80
FROM product_variants v WHERE v.sku = 'CC-VITC-030'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000007', v.id, 'BATCH-COLL-01',
       (CURRENT_DATE - INTERVAL '25 days')::date,
       (CURRENT_DATE + INTERVAL '720 days')::date,
       70, 70
FROM product_variants v WHERE v.sku = 'CC-COLL-200'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000008', v.id, 'BATCH-BIOTIN-01',
       (CURRENT_DATE - INTERVAL '25 days')::date,
       (CURRENT_DATE + INTERVAL '720 days')::date,
       100, 100
FROM product_variants v WHERE v.sku = 'CC-BIOTIN-100'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000009', v.id, 'BATCH-CLEAN-01',
       (CURRENT_DATE - INTERVAL '18 days')::date,
       (CURRENT_DATE + INTERVAL '720 days')::date,
       110, 110
FROM product_variants v WHERE v.sku = 'CC-CLEAN-150'
ON CONFLICT DO NOTHING;

INSERT INTO inventory_batches (
    id, variant_id, batch_no, mfg_date, expiry_date, qty_received, qty_remaining
)
SELECT '44444444-4444-4444-8444-000000000010', v.id, 'BATCH-ASH-01',
       (CURRENT_DATE - INTERVAL '18 days')::date,
       (CURRENT_DATE + INTERVAL '720 days')::date,
       100, 100
FROM product_variants v WHERE v.sku = 'CC-ASH-060'
ON CONFLICT DO NOTHING;

COMMIT;
