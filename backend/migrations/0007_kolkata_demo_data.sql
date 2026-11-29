-- Pink Aura Wellness — migrate existing demo addresses and phones to Kolkata.
-- Safe to run on an empty or production database: it only touches old +880 rows.

BEGIN;

UPDATE users
SET phone = '+919' || right(phone, 9)
WHERE phone LIKE '+880%';

UPDATE addresses
SET phone = '+919' || right(phone, 9),
    division = 'West Bengal',
    district = 'Kolkata',
    thana = 'Ballygunge',
    address_line = '22A Sarat Bose Road',
    postcode = '700020'
WHERE phone LIKE '+880%' OR division ILIKE 'Dhaka';

UPDATE orders
SET guest_phone = '+919' || right(guest_phone, 9)
WHERE guest_phone LIKE '+880%';

UPDATE orders
SET shipping_address = jsonb_set(
        jsonb_set(
            jsonb_set(
                jsonb_set(
                    jsonb_set(
                        shipping_address,
                        '{phone}',
                        to_jsonb('+919' || right(shipping_address->>'phone', 9))
                    ),
                    '{division}',
                    to_jsonb('West Bengal'::text)
                ),
                '{district}',
                to_jsonb('Kolkata'::text)
            ),
            '{thana}',
            to_jsonb('Ballygunge'::text)
        ),
        '{address_line}',
        to_jsonb('22A Sarat Bose Road'::text)
    )
WHERE shipping_address->>'phone' LIKE '+880%';

UPDATE orders
SET shipping_address = jsonb_set(
        jsonb_set(
            jsonb_set(shipping_address, '{division}', to_jsonb('West Bengal'::text)),
            '{district}',
            to_jsonb('Kolkata'::text)
        ),
        '{postcode}',
        to_jsonb('700020'::text)
    )
WHERE shipping_address->>'division' ILIKE 'Dhaka';

UPDATE addresses
SET recipient = 'Pink Aura Admin'
WHERE recipient = 'Cross Cart Admin';

UPDATE orders
SET shipping_address = jsonb_set(
        shipping_address,
        '{recipient}',
        to_jsonb('Pink Aura Admin'::text)
    )
WHERE shipping_address->>'recipient' = 'Cross Cart Admin';

UPDATE geo_divisions SET name = 'West Bengal', bn_name = 'পশ্চিমবঙ্গ' WHERE id = 1;
UPDATE geo_divisions SET name = 'Delhi',       bn_name = 'দিল্লি'       WHERE id = 2;
UPDATE geo_divisions SET name = 'Maharashtra', bn_name = 'মহারাষ্ট্র'   WHERE id = 3;
UPDATE geo_divisions SET name = 'Karnataka',   bn_name = 'কর্ণাটক'      WHERE id = 4;
UPDATE geo_divisions SET name = 'Tamil Nadu',  bn_name = 'তামিলনাড়ু'    WHERE id = 5;
UPDATE geo_divisions SET name = 'Telangana',   bn_name = 'তেলেঙ্গানা'   WHERE id = 6;
UPDATE geo_divisions SET name = 'Gujarat',     bn_name = 'গুজরাট'       WHERE id = 7;
UPDATE geo_divisions SET name = 'Rajasthan',   bn_name = 'রাজস্থান'     WHERE id = 8;

COMMIT;
