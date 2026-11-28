export const API_BASE =
  process.env.NEXT_PUBLIC_API_BASE_URL ?? "/api/v1";

export class ApiError extends Error {
  readonly status: number;
  readonly code: string;

  constructor(status: number, code: string, message: string) {
    super(message);
    this.name = "ApiError";
    this.status = status;
    this.code = code;
  }
}

type ApiRequestOptions = Omit<RequestInit, "body"> & {
  body?: unknown;
  token?: string | null;
};

type ErrorEnvelope = {
  error?: {
    code?: string;
    message?: string;
  };
};

function parseJson(text: string): unknown {
  if (!text) {
    return null;
  }

  try {
    return JSON.parse(text);
  } catch {
    return null;
  }
}

export async function apiRequest<T>(
  path: string,
  { body, token, headers, ...init }: ApiRequestOptions = {},
): Promise<T> {
  let response: Response;

  try {
    response = await fetch(`${API_BASE}${path}`, {
      ...init,
      credentials: "include",
      cache: "no-store",
      headers: {
        Accept: "application/json",
        ...(body !== undefined ? { "Content-Type": "application/json" } : {}),
        ...(token ? { Authorization: `Bearer ${token}` } : {}),
        ...headers,
      },
      body: body !== undefined ? JSON.stringify(body) : undefined,
    });
  } catch {
    throw new ApiError(
      0,
      "NETWORK_ERROR",
      "We couldn't reach the server. Please check your connection and try again.",
    );
  }

  const payload = parseJson(await response.text());

  if (!response.ok) {
    const error = (payload as ErrorEnvelope | null)?.error;

    throw new ApiError(
      response.status,
      error?.code ?? "REQUEST_FAILED",
      error?.message ?? "Something went wrong. Please try again.",
    );
  }

  return payload as T;
}

export type ApiUser = {
  id: string;
  full_name: string;
  email: string | null;
  phone: string | null;
  role: "customer" | "support" | "catalog_manager" | "admin" | "super_admin";
  status: "active" | "disabled";
  email_verified_at: string | null;
  phone_verified_at: string | null;
  created_at: string;
};

export type AuthResponse = {
  access_token: string;
  expires_in: number;
  user: ApiUser;
};

export type RegisterInput = {
  full_name: string;
  email?: string;
  phone?: string;
  password: string;
};

export type Address = {
  id: string;
  label: string;
  recipient: string;
  phone: string;
  division: string;
  district: string;
  thana: string;
  address_line: string;
  postcode: string | null;
  is_default: boolean;
  created_at: string;
  updated_at: string;
};

export type AddressInput = Omit<
  Address,
  "id" | "created_at" | "updated_at" | "is_default"
> & {
  is_default?: boolean;
};

export type OrderSummary = {
  id: string;
  order_number: string;
  status: string;
  payment_status: string;
  payment_provider: string | null;
  total: number;
  currency: "BDT";
  items_count: number;
  placed_at: string;
};

export type OrderDetail = OrderSummary & {
  subtotal: number;
  discount: number;
  shipping_fee: number;
  customer_note: string | null;
  shipping_address: Record<string, unknown>;
  items: Array<{
    id: string;
    product_name: string;
    variant_name: string;
    quantity: number;
    unit_price: number;
    line_total: number;
  }>;
  status_history: Array<{
    from_status: string | null;
    to_status: string;
    note: string | null;
    created_at: string;
  }>;
};
