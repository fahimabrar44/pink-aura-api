import {
  apiRequest,
  type ApiCart,
  type CheckoutPayload,
  type CheckoutValidation,
  type OrderDetail,
  type PaymentMethod,
} from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";

type LocalCartLine = {
  slug: string;
  quantity: number;
  variant?: {
    id: string;
  };
};

type VariantInfo = {
  id: string;
  name: string;
  price: number;
  stock_available: number;
  in_stock: boolean;
  is_active: boolean;
};

type ProductDetailResponse = {
  product: {
    variants?: VariantInfo[];
  };
};

const variantCache = new Map<string, Promise<VariantInfo>>();

function request<T>(
  path: string,
  options: Omit<Parameters<typeof apiRequest>[1], "token"> = {},
  authenticated = false,
): Promise<T> {
  return authenticated
    ? authorizedRequest<T>(path, options)
    : apiRequest<T>(path, options);
}

function fetchVariant(slug: string): Promise<VariantInfo> {
  const cached = variantCache.get(slug);

  if (cached) {
    return cached;
  }

  const pending = request<ProductDetailResponse>(
    `/products/${encodeURIComponent(slug)}`,
  ).then((response) => {
    const variants = response.product?.variants ?? [];
    const variant =
      variants.find((entry) => entry.is_active && entry.in_stock) ??
      variants.find((entry) => entry.is_active) ??
      variants[0];

    if (!variant) {
      throw new Error("This product is not available right now.");
    }

    return variant;
  });

  pending.catch(() => {
    variantCache.delete(slug);
  });

  variantCache.set(slug, pending);
  return pending;
}

/**
 * Mirrors the browser cart into the C API cart before checkout. The API owns
 * prices, stock checks and order totals; the local cart stays the source of
 * what the shopper picked in this session.
 */
export async function syncServerCart(
  lines: LocalCartLine[],
  authenticated: boolean,
): Promise<ApiCart> {
  if (lines.length === 0) {
    throw new Error("The cart is empty.");
  }

  const variants = await Promise.all(
    lines.map(async (line) => ({
      line,
      variantId: line.variant?.id ?? (await fetchVariant(line.slug)).id,
    })),
  );

  await request<null>("/cart", { method: "DELETE" }, authenticated);

  let latest: ApiCart | null = null;

  for (const { line, variantId } of variants) {
    latest = await request<ApiCart>(
      "/cart/items",
      {
        method: "POST",
        body: {
          variant_id: variantId,
          quantity: Math.min(99, Math.max(1, Math.trunc(line.quantity))),
        },
      },
      authenticated,
    );
  }

  return (
    latest ??
    request<ApiCart>("/cart", { method: "GET" }, authenticated)
  );
}

export function validateCheckout(
  payload: CheckoutPayload,
  authenticated: boolean,
): Promise<CheckoutValidation> {
  return request<CheckoutValidation>(
    "/checkout/validate",
    { method: "POST", body: payload },
    authenticated,
  );
}

export function placeOrder(
  payload: CheckoutPayload,
  idempotencyKey: string,
  authenticated: boolean,
): Promise<{ order: OrderDetail }> {
  return request<{ order: OrderDetail }>(
    "/orders",
    {
      method: "POST",
      body: payload,
      headers: { "Idempotency-Key": idempotencyKey },
    },
    authenticated,
  );
}

export function fetchPaymentMethods(): Promise<{ methods: PaymentMethod[] }> {
  return request<{ methods: PaymentMethod[] }>("/payments/methods");
}

export function makeIdempotencyKey(): string {
  if (typeof crypto !== "undefined" && "randomUUID" in crypto) {
    return `web-${Date.now()}-${crypto.randomUUID()}`;
  }

  return `web-${Date.now()}-${Math.random().toString(36).slice(2, 18)}`;
}
