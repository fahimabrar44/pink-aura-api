"use client";

import { useMemo, useSyncExternalStore } from "react";

import { getProduct, type Product } from "@/lib/catalog";

const STORAGE_KEY = "crosscart.cart.v1";
const MAX_QUANTITY = 20;

export type CartVariant = {
  id: string;
  name: string;
  price: number;
  compareAtPrice?: number;
};

export type CartLine = {
  /**
   * Product + variant identity. A product can appear more than once when the
   * shopper picks different variants, so the cart is keyed by both.
   */
  key: string;
  slug: string;
  quantity: number;
  variant?: CartVariant;
  /**
   * A snapshot keeps API-created products in the cart even when they are not
   * part of the curated local catalogue. Older carts without a snapshot fall
   * back to the local catalogue on hydration.
   */
  product?: Product;
};

export type DetailedCartLine = {
  key: string;
  product: Product;
  quantity: number;
  variant?: CartVariant;
  unitPrice: number;
};

let lines: CartLine[] = [];
let loaded = false;
let storageListenerAttached = false;

const listeners = new Set<() => void>();
const EMPTY_LINES: CartLine[] = [];

function emit() {
  for (const listener of listeners) {
    listener();
  }
}

function clampQuantity(value: number): number {
  if (!Number.isFinite(value)) {
    return 1;
  }
  return Math.min(MAX_QUANTITY, Math.max(1, Math.trunc(value)));
}

function cartLineKey(slug: string, variantId?: string): string {
  return variantId ? `${slug}::${variantId}` : slug;
}

function parseSnapshot(value: unknown): Product | undefined {
  if (value === null || typeof value !== "object") {
    return undefined;
  }

  const candidate = value as Partial<Product>;

  if (
    typeof candidate.slug !== "string" ||
    typeof candidate.price !== "number" ||
    !candidate.name ||
    typeof candidate.name.bn !== "string" ||
    typeof candidate.name.en !== "string"
  ) {
    return undefined;
  }

  return candidate as Product;
}

function parseVariant(value: unknown): CartVariant | undefined {
  if (value === null || typeof value !== "object") {
    return undefined;
  }

  const candidate = value as Partial<CartVariant>;

  if (
    typeof candidate.id !== "string" ||
    typeof candidate.name !== "string" ||
    typeof candidate.price !== "number"
  ) {
    return undefined;
  }

  return {
    id: candidate.id,
    name: candidate.name,
    price: candidate.price,
    compareAtPrice:
      typeof candidate.compareAtPrice === "number"
        ? candidate.compareAtPrice
        : undefined,
  };
}

function parseLines(raw: string | null): CartLine[] {
  if (!raw) {
    return [];
  }

  try {
    const parsed: unknown = JSON.parse(raw);

    if (!Array.isArray(parsed)) {
      return [];
    }

    const merged = new Map<string, CartLine>();

    for (const entry of parsed) {
      if (
        typeof entry !== "object" ||
        entry === null ||
        !("slug" in entry) ||
        !("quantity" in entry)
      ) {
        continue;
      }

      const { slug, quantity } = entry as { slug: unknown; quantity: unknown };

      if (typeof slug !== "string" || typeof quantity !== "number") {
        continue;
      }

      const product =
        parseSnapshot((entry as { product?: unknown }).product) ??
        getProduct(slug);
      const variant = parseVariant((entry as { variant?: unknown }).variant);

      if (!product) {
        continue;
      }

      const storedKey = (entry as { key?: unknown }).key;
      const key =
        typeof storedKey === "string" && storedKey.length > 0
          ? storedKey
          : cartLineKey(slug, variant?.id);
      const existing = merged.get(key);
      const next = clampQuantity((existing?.quantity ?? 0) + quantity);
      merged.set(key, { key, slug, quantity: next, variant, product });
    }

    return Array.from(merged.values());
  } catch {
    return [];
  }
}

function ensureLoaded() {
  if (loaded) {
    return;
  }

  loaded = true;

  try {
    lines = parseLines(window.localStorage.getItem(STORAGE_KEY));
  } catch {
    lines = [];
  }
}

function persist() {
  try {
    window.localStorage.setItem(STORAGE_KEY, JSON.stringify(lines));
  } catch {
    // Storage can be unavailable in private browsing; keep the in-memory cart.
  }
}

function update(next: CartLine[]) {
  lines = next;
  persist();
  emit();
}

function onStorage(event: StorageEvent) {
  if (event.key !== STORAGE_KEY) {
    return;
  }

  lines = parseLines(event.newValue);
  emit();
}

function subscribe(listener: () => void) {
  listeners.add(listener);

  if (!storageListenerAttached) {
    window.addEventListener("storage", onStorage);
    storageListenerAttached = true;
  }

  return () => {
    listeners.delete(listener);

    if (listeners.size === 0 && storageListenerAttached) {
      window.removeEventListener("storage", onStorage);
      storageListenerAttached = false;
    }
  };
}

function getSnapshot(): CartLine[] {
  ensureLoaded();
  return lines;
}

function getServerSnapshot(): CartLine[] {
  return EMPTY_LINES;
}

const subscribeHydration = () => () => {};
const getHydratedSnapshot = () => true;
const getServerHydratedSnapshot = () => false;

export function addToCart(
  productOrSlug: Product | string,
  quantity = 1,
  variant?: CartVariant,
) {
  ensureLoaded();

  const product =
    typeof productOrSlug === "string" ? getProduct(productOrSlug) : productOrSlug;

  if (!product) {
    return;
  }

  const slug = product.slug;
  const key = cartLineKey(slug, variant?.id);
  const amount = clampQuantity(quantity);
  const existing = lines.find((line) => line.key === key);
  const legacy =
    variant !== undefined
      ? lines.find((line) => line.slug === slug && !line.variant)
      : undefined;

  if (existing) {
    update(
      lines.map((line) =>
        line.key === key
          ? {
              ...line,
              quantity: clampQuantity(line.quantity + amount),
              product,
              variant,
            }
          : line,
      ),
    );
    return;
  }

  if (legacy) {
    update(
      lines.map((line) =>
        line === legacy
          ? {
              ...line,
              key,
              quantity: clampQuantity(line.quantity + amount),
              product,
              variant,
            }
          : line,
      ),
    );
    return;
  }

  update([...lines, { key, slug, quantity: amount, variant, product }]);
}

export function removeFromCart(key: string) {
  ensureLoaded();
  update(lines.filter((line) => line.key !== key));
}

export function setCartQuantity(key: string, quantity: number) {
  ensureLoaded();

  if (quantity < 1) {
    removeFromCart(key);
    return;
  }

  const amount = clampQuantity(quantity);
  update(
    lines.map((line) =>
      line.key === key ? { ...line, quantity: amount } : line,
    ),
  );
}

export function clearCart() {
  update([]);
}

export function useCart() {
  const cartLines = useSyncExternalStore(
    subscribe,
    getSnapshot,
    getServerSnapshot,
  );
  const hydrated = useSyncExternalStore(
    subscribeHydration,
    getHydratedSnapshot,
    getServerHydratedSnapshot,
  );

  const detailedLines = useMemo(
    () =>
      cartLines.flatMap((line) => {
        const product = line.product ?? getProduct(line.slug);

        if (!product) {
          return [];
        }

        return [
          {
            key: line.key,
            product,
            quantity: line.quantity,
            variant: line.variant,
            unitPrice: line.variant?.price ?? product.price,
          },
        ];
      }),
    [cartLines],
  );

  const count = useMemo(
    () => detailedLines.reduce((total, line) => total + line.quantity, 0),
    [detailedLines],
  );

  const subtotal = useMemo(
    () =>
      detailedLines.reduce(
        (total, line) => total + line.unitPrice * line.quantity,
        0,
      ),
    [detailedLines],
  );

  return {
    lines: cartLines,
    detailedLines,
    count,
    subtotal,
    hydrated,
    add: addToCart,
    remove: removeFromCart,
    setQuantity: setCartQuantity,
    clear: clearCart,
  };
}
