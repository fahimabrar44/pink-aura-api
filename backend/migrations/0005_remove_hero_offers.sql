-- Remove the two placeholder home offers that duplicated the hero message.
-- The remaining seeded offer ("Save 10% on your first order") stays available.
BEGIN;

DELETE FROM banners
WHERE id IN (
    '99999999-9999-4999-8999-000000000001',
    '99999999-9999-4999-8999-000000000002'
)
OR title IN (
    'Everyday wellness, considered',
    'Glow up your routine'
);

COMMIT;
