"use client";

import { useMemo, useSyncExternalStore } from "react";

import { getProduct, type Product } from "@/lib/catalog";

const STORAGE_KEY = "crosscart.cart.v1";
const MAX_QUANTITY = 20;

export type CartLine = {
  slug: string;
  quantity: number;
};

export type DetailedCartLine = {
  product: Product;
  quantity: number;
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

function parseLines(raw: string | null): CartLine[] {
  if (!raw) {
    return [];
  }

  try {
    const parsed: unknown = JSON.parse(raw);

    if (!Array.isArray(parsed)) {
      return [];
    }

    const merged = new Map<string, number>();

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

      if (
        typeof slug !== "string" ||
        typeof quantity !== "number" ||
        !getProduct(slug)
      ) {
        continue;
      }

      const next = clampQuantity((merged.get(slug) ?? 0) + quantity);
      merged.set(slug, next);
    }

    return Array.from(merged, ([slug, quantity]) => ({ slug, quantity }));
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

export function addToCart(slug: string, quantity = 1) {
  ensureLoaded();

  if (!getProduct(slug)) {
    return;
  }

  const amount = clampQuantity(quantity);
  const existing = lines.find((line) => line.slug === slug);

  if (existing) {
    update(
      lines.map((line) =>
        line.slug === slug
          ? { ...line, quantity: clampQuantity(line.quantity + amount) }
          : line,
      ),
    );
    return;
  }

  update([...lines, { slug, quantity: amount }]);
}

export function removeFromCart(slug: string) {
  ensureLoaded();
  update(lines.filter((line) => line.slug !== slug));
}

export function setCartQuantity(slug: string, quantity: number) {
  ensureLoaded();

  if (quantity < 1) {
    removeFromCart(slug);
    return;
  }

  const amount = clampQuantity(quantity);
  update(
    lines.map((line) =>
      line.slug === slug ? { ...line, quantity: amount } : line,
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
        const product = getProduct(line.slug);
        return product ? [{ product, quantity: line.quantity }] : [];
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
        (total, line) => total + line.product.price * line.quantity,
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
