"use client";

import { ArrowUpRight, ChevronLeft, ChevronRight, ShieldCheck, Sparkles, Star } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useRef, useState } from "react";

import { ProductMedia } from "@/components/product-media";
import { Link } from "@/i18n/navigation";
import type { Locale, Product } from "@/lib/catalog";
import { formatPrice, formatRating } from "@/lib/format";
import { cn } from "@/lib/utils";

const SWIPE_THRESHOLD = 42;
const MAX_VISIBLE = 3;

function signedOffset(index: number, active: number, count: number) {
  let offset = index - active;

  if (offset > count / 2) {
    offset -= count;
  }
  if (offset < -count / 2) {
    offset += count;
  }

  return offset;
}

function offsetTransform(offset: number, dragX: number, dragging: boolean) {
  if (offset === 0) {
    const drag = dragging ? dragX : 0;
    return `translate3d(${drag}px, 0, 0) scale(${1 - Math.min(Math.abs(drag) / 1600, 0.04)})`;
  }
  if (offset === 1) {
    return "translate3d(14px, 10px, 0) scale(0.96)";
  }
  if (offset === 2) {
    return "translate3d(28px, 20px, 0) scale(0.92)";
  }
  if (offset === -1) {
    return "translate3d(-108%, 0, 0) scale(0.96)";
  }

  return "translate3d(0, 0, 0) scale(0.9)";
}

export function HeroProductCarousel({ products }: { products: Product[] }) {
  const t = useTranslations("Hero");
  const locale = useLocale() as Locale;
  const [active, setActive] = useState(0);
  const [dragX, setDragX] = useState(0);
  const [dragging, setDragging] = useState(false);
  const startX = useRef<number | null>(null);
  const dragRef = useRef(0);
  const suppressClick = useRef(false);

  if (products.length === 0) {
    return null;
  }

  const current = products[active] ?? products[0];
  const rating = formatRating(current.rating, locale);

  function go(direction: 1 | -1) {
    setActive((value) => (value + direction + products.length) % products.length);
  }

  function finishDrag() {
    const distance = dragRef.current;
    startX.current = null;
    dragRef.current = 0;
    setDragging(false);
    setDragX(0);

    if (Math.abs(distance) >= SWIPE_THRESHOLD) {
      suppressClick.current = true;
      go(distance < 0 ? 1 : -1);
      window.setTimeout(() => {
        suppressClick.current = false;
      }, 0);
    } else if (Math.abs(distance) > 6) {
      suppressClick.current = true;
      window.setTimeout(() => {
        suppressClick.current = false;
      }, 0);
    }
  }

  return (
    <div
      className="relative mx-auto w-full max-w-[16.5rem] touch-pan-y select-none sm:max-w-[18rem] md:max-w-[17rem] xl:max-w-[18.5rem]"
      onPointerDown={(event) => {
        if (event.pointerType === "mouse" && event.button !== 0) {
          return;
        }
        startX.current = event.clientX;
        setDragging(true);
        event.currentTarget.setPointerCapture(event.pointerId);
      }}
      onPointerMove={(event) => {
        if (startX.current === null) {
          return;
        }
        const delta = event.clientX - startX.current;
        dragRef.current = delta;
        setDragX(delta);
      }}
      onPointerUp={finishDrag}
      onPointerCancel={finishDrag}
      onClickCapture={(event) => {
        if (suppressClick.current) {
          event.preventDefault();
          event.stopPropagation();
        }
      }}
      aria-roledescription="carousel"
      aria-label={t("featuredLabel")}
    >
      <div className="absolute inset-x-5 top-7 -bottom-3 -z-10 rounded-[2.6rem] bg-forest/10" />

      <div className="relative grid">
        {products.map((product, index) => {
          const offset = signedOffset(index, active, products.length);
          const visible = offset >= -1 && offset <= MAX_VISIBLE - 1;
          const front = offset === 0;

          return (
            <article
              key={product.slug}
              aria-hidden={!front}
              className={cn(
                "col-start-1 row-start-1 overflow-hidden rounded-[2.2rem] bg-forest-deep p-3 shadow-[0_32px_70px_-40px_rgba(85,24,42,0.8)] sm:rounded-[2.4rem] sm:p-3.5",
                front ? "pointer-events-auto" : "pointer-events-none",
              )}
              style={{
                transform: offsetTransform(offset, dragX, dragging && front),
                opacity: offset === 0 ? 1 : offset === 1 ? 0.58 : offset === 2 ? 0.28 : 0,
                zIndex: 10 - Math.abs(offset),
                visibility: visible ? "visible" : "hidden",
                transition: dragging
                  ? "none"
                  : "transform 480ms cubic-bezier(0.22,1,0.36,1), opacity 300ms ease",
              }}
            >
              <div className="flex items-center justify-between gap-3 px-1 pb-2 text-[9px] font-semibold uppercase tracking-[0.16em] text-cream/60">
                <span className="flex min-w-0 items-center gap-1.5 truncate">
                  <Sparkles className="size-3 shrink-0 text-gold" />
                  {t("featuredLabel")}
                </span>
                <span className="flex shrink-0 items-center gap-1 text-gold">
                  <Star className="size-3 fill-gold" />
                  {rating}
                </span>
              </div>

              <Link
                href={`/product/${product.slug}`}
                aria-label={product.name[locale]}
                className="group relative block rounded-[1.65rem] bg-[#fbe7ed] p-2"
              >
                <ProductMedia
                  src={product.imageUrl}
                  alt={product.name[locale]}
                  kind={product.kind}
                  tone={product.tone}
                  label={product.packLabel}
                  className="aspect-square w-full rounded-[1.35rem] transition-transform duration-500 group-hover:scale-[1.015]"
                />
                <span className="pointer-events-none absolute left-4 top-4 inline-flex items-center gap-1 rounded-full bg-gold px-2.5 py-1 text-[8px] font-bold uppercase tracking-[0.1em] text-forest-deep shadow-sm sm:left-5 sm:top-5">
                  <ShieldCheck className="size-3" strokeWidth={2} />
                  {t("badgeAuthentic")}
                </span>
              </Link>

              <div className="flex items-end justify-between gap-4 px-1.5 pb-1 pt-3">
                <div className="min-w-0">
                  <Link
                    href={`/product/${product.slug}`}
                    className="block truncate font-display text-lg font-semibold leading-snug text-cream transition-colors hover:text-gold sm:text-xl"
                  >
                    {product.name[locale]}
                  </Link>
                  <p className="mt-1 text-[10px] text-cream/50">
                    {product.size[locale]}
                  </p>
                </div>
                <div className="shrink-0 text-right">
                  <p className="text-base font-bold text-gold sm:text-lg">
                    {formatPrice(product.price, locale)}
                  </p>
                  {product.compareAtPrice ? (
                    <p className="text-[10px] text-cream/40 line-through">
                      {formatPrice(product.compareAtPrice, locale)}
                    </p>
                  ) : null}
                </div>
              </div>

              <Link
                href={`/product/${product.slug}`}
                className="mt-2 flex h-9 items-center justify-center gap-1.5 rounded-full border border-cream/15 text-[10px] font-semibold uppercase tracking-[0.14em] text-cream/75 transition-colors hover:bg-cream hover:text-forest"
              >
                {t("featuredCta")}
                <ArrowUpRight className="size-3.5" strokeWidth={2} />
              </Link>
            </article>
          );
        })}
      </div>

      {products.length > 1 ? (
        <>
          <button
            type="button"
            onClick={() => go(-1)}
            onPointerDown={(event) => event.stopPropagation()}
            aria-label={locale === "bn" ? "আগের পণ্য" : "Previous product"}
            className="absolute left-1 top-1/2 z-20 flex size-8 -translate-y-1/2 items-center justify-center rounded-full border border-cream/15 bg-forest-deep/85 text-cream/80 shadow-sm backdrop-blur transition-colors hover:bg-forest-deep hover:text-cream sm:size-7"
          >
            <ChevronLeft className="size-4" />
          </button>
          <button
            type="button"
            onClick={() => go(1)}
            onPointerDown={(event) => event.stopPropagation()}
            aria-label={locale === "bn" ? "পরের পণ্য" : "Next product"}
            className="absolute right-1 top-1/2 z-20 flex size-8 -translate-y-1/2 items-center justify-center rounded-full border border-cream/15 bg-forest-deep/85 text-cream/80 shadow-sm backdrop-blur transition-colors hover:bg-forest-deep hover:text-cream sm:size-7"
          >
            <ChevronRight className="size-4" />
          </button>
          <div className="absolute inset-x-0 -bottom-3 z-20 flex justify-center gap-1.5">
            {products.map((product, index) => (
              <button
                key={product.slug}
                type="button"
                onClick={() => setActive(index)}
                onPointerDown={(event) => event.stopPropagation()}
                aria-label={`${locale === "bn" ? "এই পণ্যে যান" : "Go to"} ${product.name[locale]}`}
                aria-current={index === active ? "true" : undefined}
                className={cn(
                  "size-1.5 rounded-full transition-all",
                  index === active ? "w-4 bg-forest" : "bg-forest/25 hover:bg-forest/50",
                )}
              />
            ))}
          </div>
        </>
      ) : null}
    </div>
  );
}
