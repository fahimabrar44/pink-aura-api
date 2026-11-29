# Pink Aura Wellness design system

One visual language across storefront, account, auth, 404 and admin. Keep new
screens on these tokens and utilities instead of one-off colours, radii or
heading styles.

## Brand tokens

| Token | Value | Use |
| --- | --- | --- |
| `background` | `#ffffff` | page background |
| `forest` | `#d8577f` | primary pink actions, links, active states |
| `forest-deep` | `#55182a` | burgundy headings, footer, admin sidebar |
| `clay` | `#e05a83` | eyebrows, highlights |
| `gold` | `#b76e79` | rose-gold accents, ratings |
| `sand` | `#fbe7ed` | soft blush surfaces |
| `cream` | `#fffafb` | warm off-white surfaces |

Typography is Manrope + Playfair Display in English and the matching Bengali
sans/serif pair. Prices are stored in paisa and rendered with `formatPrice`.

## Layout utilities

- `container` / `container-page` — max 80rem, responsive gutters.
- `ds-page-title` — page-level display heading.
- `ds-section-title` — section display heading.
- `ds-eyebrow` — small pink uppercase label with optional rule.
- `ds-eyebrow-light` — gold label for dark panels.
- `ds-page-copy` — readable supporting copy.
- `ds-card` — compact card surface.
- `ds-panel` — larger panel surface.
- `ds-stat-card` — dashboard/summary stat surface.
- `ds-icon-tile` — circular icon badge.
- `ds-pill`, `ds-pill-active`, `ds-pill-idle` — filter pills.
- `ds-input` — 44px form input with brand focus ring.

## Shared components

- `PageHero` — breadcrumb + eyebrow + title + copy for inner pages.
- `PageTitle` — title block without the bordered hero.
- `Breadcrumbs` — consistent breadcrumb trail (including product pages).
- `SectionHeading` — storefront section title block.
- `EmptyState` — empty cart, no orders, no results, etc.
- `AuthShell` — split auth layout with brand benefits panel.
- `NotFoundView` — branded 404 with product search and shortcuts.
- `SupportWidget` — floating WhatsApp support entry point.

## Patterns

1. **Page header:** `PageHero` for shop, categories, about, contact and content
   pages. `PageTitle` for cart, checkout, account and track order.
2. **Cards:** `ds-card` for small surfaces, `ds-panel` for content panels,
   shadcn `Card` for account/admin blocks.
3. **Empty states:** always use `EmptyState` with one primary action.
4. **Forms:** use `ds-input` or shadcn `Input`; primary buttons use `forest`
   with `cream` text.
5. **Dark sections:** `forest-deep` background, `cream` text, `gold` eyebrows.
6. **Mobile:** test at 320/360/390px; the page must never scroll horizontally.
   Fixed support controls sit at `bottom-4 right-4` and must not block primary
   actions.
7. **Admin:** separate `(admin)` layout, shadcn tables/cards, no storefront
   header, footer or support widget.
