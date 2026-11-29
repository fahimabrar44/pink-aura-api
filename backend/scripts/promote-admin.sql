-- Promote an existing Pink Aura Wellness account to administrator.
--
-- The user must already have registered through the storefront or API.
-- Usage (PowerShell):
--   & "D:\pgsql\pgsql\bin\psql.exe" -p 55432 -U crosscart -d crosscart `
--       -v email="you@example.com" -f backend\scripts\promote-admin.sql
--
-- For Docker Compose (PowerShell):
--   Get-Content backend\scripts\promote-admin.sql | `
--     docker compose exec -T postgres psql -U crosscart -d crosscart -v email="you@example.com"
--
-- The script is intentionally not a migration: production installs should
-- choose their own administrator rather than ship a known account.

UPDATE users
SET role = 'admin',
    status = 'active',
    email_verified_at = COALESCE(email_verified_at, now()),
    updated_at = now()
WHERE email = :'email'
  AND deleted_at IS NULL
RETURNING id, full_name, email, role;
