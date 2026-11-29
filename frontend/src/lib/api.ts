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
  currency: "INR";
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
    sku?: string;
    variant_id?: string | null;
    batch_allocations?: unknown[];
    created_at?: string;
  }>;
  status_history: Array<{
    from_status: string | null;
    to_status: string;
    note: string | null;
    created_at: string;
  }>;
};

export type CartItem = {
  id: string;
  variant_id: string;
  product_id: string;
  product_slug: string;
  product_name: string;
  variant_name: string;
  image_url: string | null;
  quantity: number;
  unit_price: number;
  line_total: number;
  stock: number;
};

export type ApiCart = {
  id: string;
  items: CartItem[];
  item_count: number;
  subtotal: number;
  currency: "INR";
};

export type PaymentMethod = {
  id: "cod" | "upi" | "card" | string;
  label: string;
  enabled: boolean;
  available: boolean;
};

export type CheckoutIssue = {
  code: string;
  message: string;
  variant_id?: string;
  requested_quantity?: number;
  available_quantity?: number;
};

export type CheckoutValidation = {
  cart: ApiCart | null;
  shipping_fee: number;
  discount: number;
  total: number;
  issues: CheckoutIssue[];
  currency: "INR";
  free_shipping: boolean;
};

export type CheckoutShippingAddress = {
  recipient: string;
  phone: string;
  division: string;
  district: string;
  thana: string;
  address_line: string;
  label?: string;
  postcode?: string;
  email?: string;
};

export type CheckoutPayload = {
  address_id?: string;
  shipping_address?: CheckoutShippingAddress;
  guest_email?: string;
  guest_phone?: string;
  payment_method: "cod";
  coupon_code?: string;
  customer_note?: string;
};

export type AdminDashboard = {
  orders_today: number;
  total_orders: number;
  total_revenue: number;
  customers: number;
  low_stock_variants: number;
  pending_reviews: number;
  pending_orders: number;
  confirmed_orders: number;
};

export type AdminOrder = {
  id: string;
  order_number: string;
  status: string;
  payment_status: string;
  payment_provider: string | null;
  total: number;
  currency: "INR";
  customer_name: string;
  customer_email: string | null;
  customer_phone: string | null;
  items_count: number;
  placed_at: string;
};

export type AdminProduct = {
  id: string;
  slug: string;
  name: string;
  status: "draft" | "active" | "archived";
  price: number;
  compare_at_price: number | null;
  is_featured: boolean;
  sold_count: number;
  rating: number;
  review_count: number;
  stock_available: number;
  created_at: string;
};

export type AdminCategory = {
  id: string;
  slug: string;
  name_bn: string;
  name_en: string;
  description_bn: string;
  description_en: string;
  image_url: string;
  sort_order: number;
  is_active: boolean;
  product_count: number;
  created_at: string;
  updated_at: string;
};

export type AdminCustomer = {
  id: string;
  full_name: string;
  email: string | null;
  phone: string | null;
  status: string;
  role: string;
  created_at: string;
  order_count: number;
  total_spent: number;
  last_order_at: string | null;
};

export type AdminInventoryEntry = {
  variant_id: string;
  sku: string;
  variant_name: string;
  product_id: string;
  product_name: string;
  product_slug: string;
  batch_id: string | null;
  batch_no: string | null;
  expiry_date: string | null;
  qty_remaining: number;
  variant_stock: number;
};

export type AdminReview = {
  id: string;
  rating: number;
  title: string | null;
  body: string;
  status: "pending" | "approved" | "rejected";
  admin_reply: string | null;
  created_at: string;
  product_id: string;
  product_slug: string;
  product_name: string;
  customer_name: string;
  customer_email: string;
};

export type AdminCoupon = {
  id: string;
  code: string;
  description: string | null;
  type: "percent" | "fixed" | "free_shipping";
  value: number;
  min_order: number;
  max_discount: number | null;
  starts_at: string;
  ends_at: string | null;
  usage_limit: number | null;
  per_user_limit: number | null;
  first_order_only: boolean;
  is_active: boolean;
  created_at: string;
  redemption_count?: number;
};

export type PaginatedResponse<K extends string, T> = {
  page: number;
  limit: number;
  total: number;
} & Record<K, T[]>;

export type AdminProductVariant = {
  id: string;
  name: string;
  sku: string;
  price: number;
  compare_at_price: number | null;
  weight_g: number | null;
  is_active: boolean;
  stock_available: number;
  attributes?: Record<string, unknown>;
};

export type AdminProductBatch = {
  id: string;
  variant_id: string;
  batch_no: string;
  mfg_date: string | null;
  expiry_date: string | null;
  qty_received: number;
  qty_remaining: number;
  cost_price: number | null;
};

export type AdminProductImage = {
  id?: string;
  url: string;
  public_id: string;
  alt_text: string;
  sort_order: number;
  is_primary: boolean;
};

export type AdminProductDetail = {
  id: string;
  category_id: string;
  category_slug: string;
  category_name: string;
  name: { bn: string; en: string };
  slug: string;
  sku_base: string;
  short_description: { bn: string; en: string };
  description: { bn: string; en: string };
  size: { bn: string; en: string };
  pack_label: string;
  status: "draft" | "active" | "archived";
  is_featured: boolean;
  price: number;
  compare_at_price: number | null;
  cost_price: number | null;
  badge: string | null;
  tone: string | null;
  kind: string | null;
  highlights: { bn?: string[]; en?: string[] };
  seo_title: string | null;
  seo_description: string | null;
  image_url: string;
  images?: AdminProductImage[];
  created_at: string;
  updated_at: string;
  stock_available: number;
  variants: AdminProductVariant[];
  batches: AdminProductBatch[];
};

export type AdminOrderDetail = OrderDetail & {
  items_count?: number;
  customer_name?: string | null;
  customer_email?: string | null;
  customer_phone?: string | null;
  payments?: Array<{
    id: string;
    provider: string;
    provider_txn_id: string | null;
    amount: number;
    status: string;
    created_at: string;
    updated_at: string;
  }>;
};

export type AdminCustomerDetail = {
  id: string;
  full_name: string;
  email: string | null;
  phone: string | null;
  role: ApiUser["role"];
  status: "active" | "disabled";
  email_verified_at: string | null;
  phone_verified_at: string | null;
  last_login_at: string | null;
  created_at: string;
  updated_at: string;
  order_count: number;
  total_spent: number;
  last_order_at: string | null;
  review_count: number;
  addresses: Address[];
  orders: AdminOrder[];
  reviews: Array<{
    id: string;
    rating: number;
    title: string | null;
    body: string;
    status: string;
    admin_reply: string | null;
    created_at: string;
    product_id: string;
    product_slug: string;
    product_name: string;
  }>;
};

export type AdminBanner = {
  id: string;
  placement: string;
  title: string;
  subtitle: string | null;
  image_url: string | null;
  link_url: string | null;
  cta_label: string | null;
  theme: string;
  body: string | null;
  sort_order: number;
  starts_at: string | null;
  ends_at: string | null;
  is_active: boolean;
  created_at: string;
  updated_at: string;
};

export type AdminPage = {
  id: string;
  slug: string;
  title: string;
  body_md: string;
  seo_title: string | null;
  seo_description: string | null;
  is_published: boolean;
  published_at: string | null;
  created_at: string;
  updated_at: string;
};

export type AdminFaq = {
  id: string;
  category: string;
  question: string;
  answer_md: string;
  sort_order: number;
  is_active: boolean;
  created_at: string;
  updated_at: string;
};

export type AdminContent = {
  settings: {
    "storefront.home"?: StorefrontHomeContent;
    [key: string]: unknown;
  };
  pages: AdminPage[];
  banners: AdminBanner[];
  faqs: AdminFaq[];
};

export type LocalizedCopy = {
  bn?: string;
  en?: string;
};

export type StorefrontHomeContent = {
  hero?: {
    eyebrow?: LocalizedCopy;
    titleLine1?: LocalizedCopy;
    titleLine2?: LocalizedCopy;
    description?: LocalizedCopy;
    primaryCta?: LocalizedCopy;
    secondaryCta?: LocalizedCopy;
  };
  bestsellers?: {
    eyebrow?: LocalizedCopy;
    title?: LocalizedCopy;
    subtitle?: LocalizedCopy;
  };
  story?: {
    eyebrow?: LocalizedCopy;
    title?: LocalizedCopy;
    description?: LocalizedCopy;
    cta?: LocalizedCopy;
  };
  newsletter?: {
    eyebrow?: LocalizedCopy;
    title?: LocalizedCopy;
    description?: LocalizedCopy;
  };
  announcement?: {
    message?: LocalizedCopy;
  };
};

export type SiteContentResponse = {
  home: StorefrontHomeContent;
  banners: AdminBanner[];
};
