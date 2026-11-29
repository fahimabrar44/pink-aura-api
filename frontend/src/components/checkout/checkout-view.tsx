"use client";

/* eslint-disable @next/next/no-img-element */

import {
  AlertCircle,
  ArrowLeft,
  ArrowRight,
  Banknote,
  CheckCircle2,
  Loader2,
  MapPin,
  ShieldCheck,
  Tag,
  Truck,
  Wallet,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useEffect, useMemo, useState } from "react";

import { ProductMedia } from "@/components/product-media";
import { useCart } from "@/components/cart/cart-store";
import { Link } from "@/i18n/navigation";
import {
  ApiError,
  type Address,
  type CheckoutIssue,
  type CheckoutPayload,
  type CheckoutValidation,
  type OrderDetail,
  type PaymentMethod,
} from "@/lib/api";
import { authorizedRequest, useAuth } from "@/lib/auth-store";
import {
  fetchPaymentMethods,
  makeIdempotencyKey,
  placeOrder,
  syncServerCart,
  validateCheckout,
} from "@/lib/checkout";
import { getProduct, type Locale } from "@/lib/catalog";
import { formatPrice } from "@/lib/format";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const emailPattern = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;
const phonePattern = /^(?:\+?91|0)?[6-9]\d{9}$/;

const inputClass =
  "h-11 w-full rounded-xl border border-border/80 bg-background px-3.5 text-[13px] text-foreground outline-none transition placeholder:text-muted-foreground/60 focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

type Step = "details" | "review" | "success";
type AddressMode = "saved" | "new";

type FormState = {
  recipient: string;
  phone: string;
  email: string;
  division: string;
  district: string;
  thana: string;
  address_line: string;
  postcode: string;
};

const emptyForm: FormState = {
  recipient: "",
  phone: "",
  email: "",
  division: "West Bengal",
  district: "Kolkata",
  thana: "",
  address_line: "",
  postcode: "",
};

function normalizePhone(value: string) {
  return value.replace(/[\s-]/g, "");
}

function addressField(address: Record<string, unknown>, key: string) {
  const value = address[key];
  return typeof value === "string" ? value : "";
}

function addressSummary(address: Address) {
  return joinAddress([
    address.address_line,
    address.thana,
    address.district,
    address.division,
  ]);
}

function joinAddress(parts: Array<string | null | undefined>) {
  const seen = new Set<string>();

  return parts
    .filter((part): part is string => {
      const value = part?.trim();

      if (!value) {
        return false;
      }

      const key = value.toLowerCase();

      if (seen.has(key)) {
        return false;
      }

      seen.add(key);
      return true;
    })
    .join(", ");
}

export function CheckoutView() {
  const t = useTranslations("Checkout");
  const accountT = useTranslations("Account");
  const cartT = useTranslations("Cart");
  const locale = useLocale() as Locale;
  const cart = useCart();
  const { status, user } = useAuth();

  const [step, setStep] = useState<Step>("details");
  const [form, setForm] = useState<FormState>(emptyForm);
  const [addresses, setAddresses] = useState<Address[]>([]);
  const [addressMode, setAddressMode] = useState<AddressMode>("new");
  const [selectedAddressId, setSelectedAddressId] = useState("");
  const [addressLoading, setAddressLoading] = useState(false);
  const [methods, setMethods] = useState<PaymentMethod[]>([
    { id: "cod", label: "Cash on delivery", enabled: true, available: true },
  ]);
  const [coupon, setCoupon] = useState("");
  const [note, setNote] = useState("");
  const [validation, setValidation] = useState<CheckoutValidation | null>(null);
  const [payload, setPayload] = useState<CheckoutPayload | null>(null);
  const [idempotencyKey, setIdempotencyKey] = useState("");
  const [issues, setIssues] = useState<CheckoutIssue[]>([]);
  const [order, setOrder] = useState<OrderDetail | null>(null);
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);

  const selectedAddress = useMemo(
    () => addresses.find((address) => address.id === selectedAddressId) ?? null,
    [addresses, selectedAddressId],
  );

  const usingSavedAddress =
    status === "authenticated" &&
    addressMode === "saved" &&
    selectedAddress !== null;

  const otherMethods = methods.filter(
    (method) => method.id === "upi" || method.id === "card",
  );

  useEffect(() => {
    let active = true;

    fetchPaymentMethods()
      .then((response) => {
        if (active && Array.isArray(response.methods) && response.methods.length > 0) {
          setMethods(response.methods);
        }
      })
      .catch(() => {
        // COD is the fallback; the API remains authoritative when placing.
      });

    return () => {
      active = false;
    };
  }, []);

  useEffect(() => {
    if (status !== "authenticated") {
      return;
    }

    let active = true;
    // eslint-disable-next-line react-hooks/set-state-in-effect
    setAddressLoading(true);

    authorizedRequest<{ addresses: Address[] }>("/account/addresses")
      .then((response) => {
        if (!active) {
          return;
        }

        const list = response.addresses ?? [];
        setAddresses(list);

        if (list.length > 0) {
          const preferred = list.find((address) => address.is_default) ?? list[0];
          setSelectedAddressId(preferred.id);
          setAddressMode("saved");
        } else {
          setAddressMode("new");
        }
      })
      .catch(() => {
        if (active) {
          setAddresses([]);
          setAddressMode("new");
        }
      })
      .finally(() => {
        if (active) {
          setAddressLoading(false);
        }
      });

    return () => {
      active = false;
    };
  }, [status]);

  useEffect(() => {
    if (!user) {
      return;
    }

    // Prefill once from the signed-in account; every field stays editable.
    // eslint-disable-next-line react-hooks/set-state-in-effect
    setForm((current) => ({
      ...current,
      recipient: current.recipient || user.full_name,
      phone: current.phone || user.phone || "",
      email: current.email || user.email || "",
    }));
  }, [user]);

  function update(field: keyof FormState, value: string) {
    setForm((current) => ({ ...current, [field]: value }));
    if (error) {
      setError("");
    }
  }

  function validateDetails(): string {
    if (usingSavedAddress) {
      return "";
    }

    if (
      !form.recipient.trim() ||
      !form.phone.trim() ||
      !form.district.trim() ||
      !form.thana.trim() ||
      form.address_line.trim().length < 3
    ) {
      return t("requiredFields");
    }

    if (!phonePattern.test(normalizePhone(form.phone))) {
      return t("invalidPhone");
    }

    const email = form.email.trim();

    if (status !== "authenticated" && !emailPattern.test(email)) {
      return t("invalidEmail");
    }

    if (email && !emailPattern.test(email)) {
      return t("invalidEmail");
    }

    return "";
  }

  function buildPayload(): CheckoutPayload {
    const base: CheckoutPayload = {
      payment_method: "cod",
      ...(coupon.trim() ? { coupon_code: coupon.trim() } : {}),
      ...(note.trim() ? { customer_note: note.trim() } : {}),
    };

    if (usingSavedAddress && selectedAddress) {
      return { ...base, address_id: selectedAddress.id };
    }

    const phone = normalizePhone(form.phone);
    const email = form.email.trim();

    return {
      ...base,
      shipping_address: {
        recipient: form.recipient.trim(),
        phone,
        division: form.division,
        district: form.district.trim(),
        thana: form.thana.trim(),
        address_line: form.address_line.trim(),
        label: "Shipping",
        ...(form.postcode.trim() ? { postcode: form.postcode.trim() } : {}),
        ...(email ? { email } : {}),
      },
      ...(status !== "authenticated" && email ? { guest_email: email } : {}),
      ...(status !== "authenticated" ? { guest_phone: phone } : {}),
    };
  }

  async function handleContinue() {
    setError("");
    setIssues([]);

    const localError = validateDetails();

    if (localError) {
      setError(localError);
      return;
    }

    if (!cart.hydrated || cart.lines.length === 0) {
      setError(t("emptyTitle"));
      return;
    }

    const authenticated = status === "authenticated";
    setBusy(true);

    try {
      await syncServerCart(cart.lines, authenticated);
      const nextPayload = buildPayload();
      const result = await validateCheckout(nextPayload, authenticated);

      setValidation(result);
      setPayload(nextPayload);
      setIssues(result.issues ?? []);
      setIdempotencyKey(makeIdempotencyKey());
      setStep("review");
      window.scrollTo({ top: 0, behavior: "smooth" });
    } catch (caught) {
      if (caught instanceof ApiError) {
        if (caught.status === 409 || caught.code === "OUT_OF_STOCK") {
          setError(t("stockError"));
        } else {
          setError(caught.message);
        }
      } else if (caught instanceof Error && caught.message) {
        setError(caught.message);
      } else {
        setError(t("cartSyncError"));
      }
    } finally {
      setBusy(false);
    }
  }

  async function handlePlaceOrder() {
    if (!payload || issues.length > 0) {
      return;
    }

    setBusy(true);
    setError("");

    try {
      const response = await placeOrder(
        payload,
        idempotencyKey,
        status === "authenticated",
      );

      setOrder(response.order);
      setStep("success");
      cart.clear();
      window.scrollTo({ top: 0, behavior: "smooth" });
    } catch (caught) {
      if (caught instanceof ApiError) {
        if (caught.status === 409 || caught.code === "OUT_OF_STOCK") {
          setError(t("stockError"));
        } else {
          setError(caught.message);
        }
      } else {
        setError(t("genericError"));
      }
    } finally {
      setBusy(false);
    }
  }

  function backToDetails() {
    setStep("details");
    setValidation(null);
    setPayload(null);
    setIssues([]);
    setError("");
    setIdempotencyKey("");
    window.scrollTo({ top: 0, behavior: "smooth" });
  }

  function removeCoupon() {
    setCoupon("");
    setIssues([]);
    setValidation(null);
    setPayload(null);
    setIdempotencyKey("");
    setStep("details");
    setError("");
  }

  if (cart.hydrated && cart.lines.length === 0 && step !== "success") {
    return (
      <div className={cn(container, "py-14 sm:py-20")}>
        <div className="mx-auto max-w-2xl rounded-[2rem] border border-dashed border-forest/20 bg-card/60 px-6 py-14 text-center sm:py-20">
          <span className="mx-auto flex size-16 items-center justify-center rounded-full bg-forest/8 text-forest">
            <Wallet className="size-7" strokeWidth={1.6} />
          </span>
          <h1 className="mt-5 font-display text-2xl font-semibold text-forest-deep">
            {t("emptyTitle")}
          </h1>
          <p className="mx-auto mt-2 max-w-md text-sm leading-6 text-muted-foreground">
            {t("emptyDescription")}
          </p>
          <div className="mt-6 flex flex-wrap justify-center gap-2">
            <Link
              href="/shop"
              className="inline-flex h-11 items-center gap-1.5 rounded-full bg-forest px-6 text-sm font-semibold text-cream transition-colors hover:bg-forest-deep"
            >
              {t("backToShop")}
              <ArrowRight className="size-4" />
            </Link>
            <Link
              href="/cart"
              className="inline-flex h-11 items-center rounded-full border border-forest/20 px-6 text-sm font-semibold text-forest transition-colors hover:bg-forest/5"
            >
              {t("backToCart")}
            </Link>
          </div>
        </div>
      </div>
    );
  }

  if (step === "success" && order) {
    const shipping = order.shipping_address;
    const summary = joinAddress([
      addressField(shipping, "address_line"),
      addressField(shipping, "thana"),
      addressField(shipping, "district"),
      addressField(shipping, "division"),
    ]);

    return (
      <div className={cn(container, "py-12 sm:py-16")}>
        <div className="mx-auto max-w-3xl">
          <div className="rounded-[2rem] border border-forest/15 bg-card p-6 text-center shadow-sm sm:p-10">
            <span className="mx-auto flex size-16 items-center justify-center rounded-full bg-forest text-cream">
              <CheckCircle2 className="size-8" strokeWidth={1.8} />
            </span>
            <p className="mt-5 text-[10px] font-bold uppercase tracking-[0.22em] text-clay">
              {t("eyebrow")}
            </p>
            <h1 className="mt-2 font-display text-3xl font-semibold text-forest-deep sm:text-4xl">
              {t("successTitle")}
            </h1>
            <p className="mx-auto mt-3 max-w-lg text-sm leading-7 text-muted-foreground">
              {t("successDescription")}
            </p>

            <div className="mt-7 grid gap-3 rounded-2xl bg-sand/50 p-4 text-left sm:grid-cols-2 sm:p-5">
              <div>
                <p className="text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                  {t("orderNumber")}
                </p>
                <p className="mt-1 font-display text-lg font-semibold text-forest-deep">
                  {order.order_number}
                </p>
              </div>
              <div>
                <p className="text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                  {t("successTotal")}
                </p>
                <p className="mt-1 font-display text-lg font-semibold text-forest">
                  {formatPrice(order.total, locale)}
                </p>
              </div>
              <div>
                <p className="text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                  {t("successPayment")}
                </p>
                <p className="mt-1 flex items-center gap-1.5 text-sm font-semibold text-forest-deep">
                  <Banknote className="size-4 text-forest" />
                  {t("codTitle")}
                </p>
              </div>
              <div>
                <p className="text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                  {t("successAddress")}
                </p>
                <p className="mt-1 text-[12px] leading-5 text-forest-deep">
                  {addressField(shipping, "recipient")}
                  {summary ? ` · ${summary}` : ""}
                </p>
              </div>
            </div>

            <p className="mx-auto mt-5 max-w-lg rounded-xl bg-forest/5 px-4 py-3 text-[11.5px] leading-5 text-forest/75">
              {t("successContact")}
            </p>
            <p className="mx-auto mt-2 max-w-lg text-[10.5px] leading-5 text-muted-foreground">
              {t("trackOrderNote")}
            </p>

            <div className="mt-6 flex flex-wrap justify-center gap-2">
              {status === "authenticated" ? (
                <Link
                  href={`/account/orders/${order.id}`}
                  className="inline-flex h-11 items-center gap-1.5 rounded-full bg-forest px-6 text-sm font-semibold text-cream transition-colors hover:bg-forest-deep"
                >
                  {t("viewOrder")}
                  <ArrowRight className="size-4" />
                </Link>
              ) : null}
              <Link
                href={`/track-order?order=${encodeURIComponent(order.order_number)}`}
                className="inline-flex h-11 items-center gap-1.5 rounded-full border border-forest/20 px-6 text-sm font-semibold text-forest transition-colors hover:bg-forest/5"
              >
                {t("trackOrder")}
                <ArrowRight className="size-4" />
              </Link>
              <Link
                href="/shop"
                className={cn(
                  "inline-flex h-11 items-center gap-1.5 rounded-full px-6 text-sm font-semibold transition-colors",
                  status === "authenticated"
                    ? "border border-forest/20 text-forest hover:bg-forest/5"
                    : "bg-forest text-cream hover:bg-forest-deep",
                )}
              >
                {t("continueShopping")}
                <ArrowRight className="size-4" />
              </Link>
            </div>
          </div>
        </div>
      </div>
    );
  }

  const itemCount = validation?.cart?.item_count ?? cart.count;
  const subtotal = validation?.cart?.subtotal ?? cart.subtotal;
  const discount = validation?.discount ?? 0;
  const shippingFee = validation?.shipping_fee ?? null;
  const total = validation?.total ?? cart.subtotal;
  const hasIssues = issues.length > 0;
  const couponIssue = issues.find((issue) => issue.code === "INVALID_COUPON");
  const stockIssues = issues.filter((issue) => issue.code === "OUT_OF_STOCK");
  const otherIssues = issues.filter(
    (issue) => issue.code !== "INVALID_COUPON" && issue.code !== "OUT_OF_STOCK",
  );

  return (
    <div className={cn(container, "py-10 sm:py-14")}>
      <div className="max-w-2xl">
        <p className="text-[10px] font-bold uppercase tracking-[0.22em] text-clay">
          {t("eyebrow")}
        </p>
        <h1 className="mt-2 font-display text-3xl font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-4xl">
          {step === "review" ? t("reviewTitle") : t("title")}
        </h1>
        <p className="mt-3 max-w-xl text-sm leading-7 text-muted-foreground">
          {step === "review" ? t("reviewDescription") : t("description")}
        </p>
      </div>

      <ol className="mt-6 grid max-w-2xl grid-cols-3 gap-2">
        {[
          { key: "address", icon: MapPin, title: t("steps.address.title") },
          { key: "payment", icon: Wallet, title: t("steps.payment.title") },
          { key: "confirm", icon: ShieldCheck, title: t("steps.confirm.title") },
        ].map((item, index) => {
          const active = step === "details" ? index <= 1 : index <= 2;
          const current = step === "details" ? index === 0 : index === 2;

          return (
            <li
              key={item.key}
              className={cn(
                "flex flex-col items-center justify-center gap-1 rounded-xl border px-1.5 py-2 text-center text-[9.5px] font-semibold leading-tight transition-colors sm:flex-row sm:gap-2 sm:px-3 sm:text-[10.5px]",
                current
                  ? "border-forest bg-forest text-cream"
                  : active
                    ? "border-forest/20 bg-forest/5 text-forest"
                    : "border-border/70 bg-card text-muted-foreground",
              )}
            >
              <item.icon className="size-3.5 shrink-0" strokeWidth={1.9} />
              <span className="text-balance sm:truncate">{item.title}</span>
            </li>
          );
        })}
      </ol>

      <form
        noValidate
        onSubmit={(event) => {
          event.preventDefault();

          if (step === "details") {
            void handleContinue();
          } else {
            void handlePlaceOrder();
          }
        }}
        className="mt-6 grid gap-6 lg:grid-cols-[minmax(0,1fr)_360px] lg:items-start"
      >
        <div className="space-y-4">
          {error ? (
            <p
              aria-live="polite"
              className="flex items-start gap-2 rounded-2xl border border-clay/20 bg-clay/5 px-4 py-3 text-[12px] font-medium text-clay"
            >
              <AlertCircle className="mt-0.5 size-4 shrink-0" />
              {error}
            </p>
          ) : null}

          {step === "details" ? (
            <>
              <section className="rounded-[1.8rem] border border-border/70 bg-card p-4 shadow-xs sm:p-6">
                <div className="flex items-start gap-3">
                  <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-forest/8 text-forest">
                    <MapPin className="size-4" strokeWidth={1.9} />
                  </span>
                  <div>
                    <h2 className="font-display text-xl font-semibold text-forest-deep">
                      {t("deliveryTitle")}
                    </h2>
                    <p className="mt-0.5 text-[11.5px] text-muted-foreground">
                      {t("deliveryDescription")}
                    </p>
                  </div>
                </div>

                {status === "guest" ? (
                  <div className="mt-4 flex flex-wrap items-center justify-between gap-2 rounded-2xl bg-sand/60 px-3.5 py-3">
                    <div>
                      <p className="text-[11.5px] font-semibold text-forest-deep">
                        {t("signInTitle")}
                      </p>
                      <p className="mt-0.5 text-[10.5px] text-muted-foreground">
                        {t("signInDescription")}
                      </p>
                    </div>
                    <Link
                      href="/auth/login?next=%2Fcheckout"
                      className="inline-flex h-9 items-center rounded-full bg-forest px-4 text-[11px] font-semibold text-cream transition-colors hover:bg-forest-deep"
                    >
                      {t("signInCta")}
                    </Link>
                  </div>
                ) : null}

                {status === "guest" ? (
                  <p className="mt-2 flex items-start gap-1.5 text-[10.5px] leading-5 text-forest/65">
                    <ShieldCheck className="mt-0.5 size-3.5 shrink-0 text-forest" />
                    {t("guestNote")}
                  </p>
                ) : null}

                {status === "authenticated" && addressLoading ? (
                  <div className="mt-4 space-y-2">
                    <div className="h-20 animate-pulse rounded-2xl bg-muted" />
                    <div className="h-20 animate-pulse rounded-2xl bg-muted" />
                  </div>
                ) : null}

                {status === "authenticated" && !addressLoading && addresses.length > 0 ? (
                  <div className="mt-4 space-y-2">
                    {addresses.map((address) => {
                      const checked =
                        addressMode === "saved" &&
                        selectedAddressId === address.id;

                      return (
                        <label
                          key={address.id}
                          className={cn(
                            "flex cursor-pointer gap-3 rounded-2xl border p-3.5 transition-colors",
                            checked
                              ? "border-forest/45 bg-forest/5"
                              : "border-border/70 hover:border-forest/25",
                          )}
                        >
                          <input
                            type="radio"
                            name="delivery-address"
                            checked={checked}
                            onChange={() => {
                              setAddressMode("saved");
                              setSelectedAddressId(address.id);
                            }}
                            className="mt-1 size-3.5 shrink-0 accent-forest"
                          />
                          <span className="min-w-0">
                            <span className="flex flex-wrap items-center gap-2">
                              <span className="text-[12px] font-semibold text-forest-deep">
                                {address.label || accountT("emptyAddressLabel")}
                              </span>
                              {address.is_default ? (
                                <span className="rounded-full bg-gold/20 px-1.5 py-0.5 text-[8px] font-bold uppercase tracking-[0.1em] text-forest-deep">
                                  {accountT("default")}
                                </span>
                              ) : null}
                            </span>
                            <span className="mt-1 block text-[11.5px] font-medium text-forest-deep">
                              {address.recipient} · {address.phone}
                            </span>
                            <span className="mt-0.5 block text-[11px] leading-5 text-muted-foreground">
                              {addressSummary(address)}
                              {address.postcode ? ` - ${address.postcode}` : ""}
                            </span>
                          </span>
                        </label>
                      );
                    })}

                    <label
                      className={cn(
                        "flex cursor-pointer items-center gap-3 rounded-2xl border p-3.5 transition-colors",
                        addressMode === "new"
                          ? "border-forest/45 bg-forest/5"
                          : "border-border/70 hover:border-forest/25",
                      )}
                    >
                      <input
                        type="radio"
                        name="delivery-address"
                        checked={addressMode === "new"}
                        onChange={() => setAddressMode("new")}
                        className="size-3.5 shrink-0 accent-forest"
                      />
                      <span className="text-[12px] font-semibold text-forest-deep">
                        {t("newAddress")}
                      </span>
                    </label>

                    <Link
                      href="/account/addresses"
                      className="inline-flex text-[10.5px] font-semibold text-forest/60 underline-offset-4 hover:text-forest hover:underline"
                    >
                      {t("manageAddresses")}
                    </Link>
                  </div>
                ) : null}

                {(addressMode === "new" || status !== "authenticated") &&
                !(status === "authenticated" && addressLoading) ? (
                  <div className="mt-4 grid gap-3 sm:grid-cols-2">
                    <div>
                      <label
                        className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                        htmlFor="checkout-recipient"
                      >
                        {accountT("recipient")}
                      </label>
                      <input
                        id="checkout-recipient"
                        value={form.recipient}
                        onChange={(event) => update("recipient", event.target.value)}
                        autoComplete="name"
                        className={inputClass}
                        required
                      />
                    </div>
                    <div>
                      <label
                        className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                        htmlFor="checkout-phone"
                      >
                        {accountT("addressPhone")}
                      </label>
                      <input
                        id="checkout-phone"
                        type="tel"
                        value={form.phone}
                        onChange={(event) => update("phone", event.target.value)}
                        autoComplete="tel"
                        placeholder="98300 12345"
                        className={inputClass}
                        required
                      />
                    </div>
                    <div className="sm:col-span-2">
                      <label
                        className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                        htmlFor="checkout-email"
                      >
                        {t("email")}
                        {status !== "authenticated" ? " *" : ""}
                      </label>
                      <input
                        id="checkout-email"
                        type="email"
                        value={form.email}
                        onChange={(event) => update("email", event.target.value)}
                        autoComplete="email"
                        className={inputClass}
                        required={status !== "authenticated"}
                      />
                      <p className="mt-1 text-[10px] text-muted-foreground">
                        {t("emailHint")}
                      </p>
                    </div>
                    <div>
                      <label
                        className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                        htmlFor="checkout-division"
                      >
                        {accountT("division")}
                      </label>
                      <input
                        id="checkout-division"
                        value={form.division}
                        onChange={(event) => update("division", event.target.value)}
                        autoComplete="address-level1"
                        className={inputClass}
                        required
                      />
                    </div>
                    <div>
                      <label
                        className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                        htmlFor="checkout-district"
                      >
                        {accountT("district")}
                      </label>
                      <input
                        id="checkout-district"
                        value={form.district}
                        onChange={(event) => update("district", event.target.value)}
                        className={inputClass}
                        required
                      />
                    </div>
                    <div>
                      <label
                        className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                        htmlFor="checkout-thana"
                      >
                        {accountT("thana")}
                      </label>
                      <input
                        id="checkout-thana"
                        value={form.thana}
                        onChange={(event) => update("thana", event.target.value)}
                        className={inputClass}
                        required
                      />
                    </div>
                    <div>
                      <label
                        className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                        htmlFor="checkout-postcode"
                      >
                        {accountT("postcode")}
                      </label>
                      <input
                        id="checkout-postcode"
                        value={form.postcode}
                        onChange={(event) => update("postcode", event.target.value)}
                        autoComplete="postal-code"
                        className={inputClass}
                      />
                    </div>
                    <div className="sm:col-span-2">
                      <label
                        className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                        htmlFor="checkout-address-line"
                      >
                        {accountT("addressLine")}
                      </label>
                      <textarea
                        id="checkout-address-line"
                        value={form.address_line}
                        onChange={(event) =>
                          update("address_line", event.target.value)
                        }
                        autoComplete="street-address"
                        className={cn(
                          inputClass,
                          "h-auto min-h-20 resize-y py-2.5 leading-5",
                        )}
                        required
                      />
                    </div>
                  </div>
                ) : null}

                <div className="mt-4">
                  <label
                    className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                    htmlFor="checkout-note"
                  >
                    {t("noteTitle")}
                  </label>
                  <textarea
                    id="checkout-note"
                    value={note}
                    onChange={(event) => setNote(event.target.value)}
                    placeholder={t("notePlaceholder")}
                    maxLength={2000}
                    className={cn(
                      inputClass,
                      "h-auto min-h-16 resize-y py-2.5 leading-5",
                    )}
                  />
                </div>
              </section>

              <section className="rounded-[1.8rem] border border-border/70 bg-card p-4 shadow-xs sm:p-6">
                <div className="flex items-start gap-3">
                  <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-forest/8 text-forest">
                    <Wallet className="size-4" strokeWidth={1.9} />
                  </span>
                  <div>
                    <h2 className="font-display text-xl font-semibold text-forest-deep">
                      {t("paymentTitle")}
                    </h2>
                    <p className="mt-0.5 text-[11.5px] text-muted-foreground">
                      {t("paymentDescription")}
                    </p>
                  </div>
                </div>

                <div className="mt-4 rounded-2xl border-2 border-forest/70 bg-forest/5 p-4">
                  <div className="flex items-start gap-3">
                    <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-forest text-cream">
                      <Banknote className="size-4" />
                    </span>
                    <div className="min-w-0 flex-1">
                      <div className="flex flex-wrap items-center gap-2">
                        <p className="text-[12.5px] font-semibold text-forest-deep">
                          {t("codTitle")}
                        </p>
                        <span className="rounded-full bg-gold/25 px-2 py-0.5 text-[8px] font-bold uppercase tracking-[0.1em] text-forest-deep">
                          {t("recommended")}
                        </span>
                      </div>
                      <p className="mt-1 text-[11px] leading-5 text-forest/70">
                        {t("codDescription")}
                      </p>
                    </div>
                    <span className="flex size-5 shrink-0 items-center justify-center rounded-full bg-forest text-cream">
                      <CheckCircle2 className="size-3.5" />
                    </span>
                  </div>
                </div>

                {otherMethods.length > 0 ? (
                  <div className="mt-2 grid gap-2 sm:grid-cols-3">
                    {otherMethods.map((method) => (
                      <div
                        key={method.id}
                        className="flex items-center justify-between gap-2 rounded-xl border border-border/60 bg-muted/30 px-3 py-2.5 opacity-70"
                      >
                        <span className="text-[11px] font-semibold text-muted-foreground">
                          {method.label}
                        </span>
                        <span className="text-[8px] font-bold uppercase tracking-[0.08em] text-muted-foreground/70">
                          {t("comingSoon")}
                        </span>
                      </div>
                    ))}
                  </div>
                ) : null}

                <p className="mt-3 text-[10.5px] leading-5 text-muted-foreground">
                  {t("gatewayNote")}
                </p>
              </section>
            </>
          ) : (
            <>
              {hasIssues ? (
                <div className="space-y-2">
                  {couponIssue ? (
                    <div className="flex flex-wrap items-center justify-between gap-2 rounded-2xl border border-gold/40 bg-gold/10 px-4 py-3">
                      <p className="text-[11.5px] font-medium text-forest-deep">
                        {t("couponInvalid")} {couponIssue.message}
                      </p>
                      <button
                        type="button"
                        onClick={removeCoupon}
                        className="text-[10.5px] font-semibold text-forest underline underline-offset-4"
                      >
                        {t("couponRemove")}
                      </button>
                    </div>
                  ) : null}

                  {stockIssues.map((issue) => (
                    <div
                      key={`${issue.variant_id}-${issue.code}`}
                      className="rounded-2xl border border-clay/20 bg-clay/5 px-4 py-3 text-[11.5px] font-medium text-clay"
                    >
                      <p>{t("stockError")}</p>
                      {issue.requested_quantity !== undefined &&
                      issue.available_quantity !== undefined ? (
                        <p className="mt-1 text-[10.5px] opacity-80">
                          Requested {issue.requested_quantity}, available{" "}
                          {issue.available_quantity}.
                        </p>
                      ) : null}
                      <Link
                        href="/cart"
                        className="mt-1 inline-flex text-[10.5px] font-semibold underline underline-offset-4"
                      >
                        {t("backToCart")}
                      </Link>
                    </div>
                  ))}

                  {otherIssues.map((issue, index) => (
                    <p
                      key={`${issue.code}-${index}`}
                      className="rounded-2xl border border-clay/20 bg-clay/5 px-4 py-3 text-[11.5px] font-medium text-clay"
                    >
                      {issue.message}
                    </p>
                  ))}
                </div>
              ) : null}

              <section className="rounded-[1.8rem] border border-border/70 bg-card p-4 shadow-xs sm:p-6">
                <div className="flex items-center justify-between gap-3">
                  <h2 className="font-display text-xl font-semibold text-forest-deep">
                    {t("summaryTitle")}
                  </h2>
                  <button
                    type="button"
                    onClick={backToDetails}
                    className="inline-flex items-center gap-1 text-[10.5px] font-semibold text-forest/65 hover:text-forest"
                  >
                    <ArrowLeft className="size-3" />
                    {t("editDetails")}
                  </button>
                </div>

                <ul className="mt-4 divide-y divide-border/60">
                  {(validation?.cart?.items ?? []).map((item) => {
                    const localProduct = getProduct(item.product_slug);

                    return (
                      <li
                        key={item.id}
                        className="flex gap-3 py-3 first:pt-0 last:pb-0"
                      >
                        {localProduct ? (
                          <ProductMedia
                            src={item.image_url ?? localProduct.imageUrl}
                            alt={item.product_name}
                            kind={localProduct.kind}
                            tone={localProduct.tone}
                            label={localProduct.packLabel}
                            className="size-16 shrink-0 rounded-xl"
                          />
                        ) : item.image_url ? (
                          <img
                            src={item.image_url}
                            alt={item.product_name}
                            className="size-16 shrink-0 rounded-xl object-cover"
                          />
                        ) : (
                          <span className="flex size-16 shrink-0 items-center justify-center rounded-xl bg-forest/8 text-forest">
                            <Tag className="size-5" />
                          </span>
                        )}
                        <div className="min-w-0 flex-1">
                          <p className="text-[12px] font-semibold leading-5 text-forest-deep">
                            {localProduct
                              ? localProduct.name[locale]
                              : item.product_name}
                          </p>
                          <p className="mt-0.5 text-[10.5px] text-muted-foreground">
                            {item.variant_name} · {item.quantity} ×{" "}
                            {formatPrice(item.unit_price, locale)}
                          </p>
                        </div>
                        <p className="text-[12px] font-bold text-forest-deep">
                          {formatPrice(item.line_total, locale)}
                        </p>
                      </li>
                    );
                  })}
                </ul>
              </section>

              <section className="grid gap-3 sm:grid-cols-2">
                <div className="rounded-[1.5rem] border border-border/70 bg-card p-4 shadow-xs">
                  <p className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    <MapPin className="size-3.5 text-forest" />
                    {t("successAddress")}
                  </p>
                  {usingSavedAddress && selectedAddress ? (
                    <>
                      <p className="mt-2 text-[12px] font-semibold text-forest-deep">
                        {selectedAddress.recipient} · {selectedAddress.phone}
                      </p>
                      <p className="mt-1 text-[11px] leading-5 text-muted-foreground">
                        {addressSummary(selectedAddress)}
                        {selectedAddress.postcode
                          ? ` - ${selectedAddress.postcode}`
                          : ""}
                      </p>
                    </>
                  ) : (
                    <>
                      <p className="mt-2 text-[12px] font-semibold text-forest-deep">
                        {form.recipient} · {normalizePhone(form.phone)}
                      </p>
                      <p className="mt-1 text-[11px] leading-5 text-muted-foreground">
                        {joinAddress([
                          form.address_line,
                          form.thana,
                          form.district,
                          form.division,
                        ])}
                        {form.postcode ? ` - ${form.postcode}` : ""}
                      </p>
                    </>
                  )}
                </div>
                <div className="rounded-[1.5rem] border border-border/70 bg-card p-4 shadow-xs">
                  <p className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    <Banknote className="size-3.5 text-forest" />
                    {t("successPayment")}
                  </p>
                  <p className="mt-2 text-[12px] font-semibold text-forest-deep">
                    {t("codTitle")}
                  </p>
                  <p className="mt-1 text-[11px] leading-5 text-muted-foreground">
                    {t("codDescription")}
                  </p>
                  {note.trim() ? (
                    <p className="mt-2 rounded-lg bg-sand/60 px-2.5 py-2 text-[10.5px] leading-5 text-forest/75">
                      {note.trim()}
                    </p>
                  ) : null}
                </div>
              </section>
            </>
          )}
        </div>

        <aside className="lg:sticky lg:top-28">
          <div className="rounded-[1.8rem] border border-border/70 bg-card p-5 shadow-sm sm:p-6">
            <h2 className="font-display text-xl font-semibold text-forest-deep">
              {t("summaryTitle")}
            </h2>
            <p className="mt-1 text-[11px] text-muted-foreground">
              {cartT("itemCount", { count: itemCount })}
            </p>

            <dl className="mt-5 space-y-3 text-sm">
              <div className="flex items-center justify-between gap-4">
                <dt className="text-muted-foreground">{t("subtotal")}</dt>
                <dd className="font-semibold text-forest-deep">
                  {formatPrice(subtotal, locale)}
                </dd>
              </div>
              <div className="flex items-center justify-between gap-4">
                <dt className="text-muted-foreground">{t("shipping")}</dt>
                <dd className="text-[11px] text-muted-foreground">
                  {shippingFee === null
                    ? t("calculatedAtReview")
                    : shippingFee === 0
                      ? t("freeDelivery")
                      : formatPrice(shippingFee, locale)}
                </dd>
              </div>
              {discount > 0 ? (
                <div className="flex items-center justify-between gap-4 text-forest">
                  <dt>{t("discount")}</dt>
                  <dd className="font-semibold">
                    −{formatPrice(discount, locale)}
                  </dd>
                </div>
              ) : null}
            </dl>

            {step === "details" ? (
              <div className="mt-4">
                <label
                  htmlFor="checkout-coupon"
                  className="mb-1 block text-[10.5px] font-semibold text-forest-deep"
                >
                  {t("couponTitle")}
                </label>
                <div className="flex items-center gap-2 rounded-xl border border-border/80 bg-background px-3">
                  <Tag className="size-3.5 shrink-0 text-muted-foreground" />
                  <input
                    id="checkout-coupon"
                    value={coupon}
                    onChange={(event) => setCoupon(event.target.value.toUpperCase())}
                    placeholder={t("couponPlaceholder")}
                    autoComplete="off"
                    className="h-10 min-w-0 flex-1 bg-transparent text-[12px] uppercase outline-none placeholder:normal-case placeholder:text-muted-foreground/60"
                  />
                </div>
                <p className="mt-1 text-[10px] text-muted-foreground">
                  {t("couponHint")}
                </p>
              </div>
            ) : coupon ? (
              <div className="mt-4 flex items-center justify-between gap-2 rounded-xl bg-forest/5 px-3 py-2.5">
                <span className="flex items-center gap-1.5 text-[11px] font-semibold text-forest">
                  <Tag className="size-3.5" />
                  {coupon}
                </span>
                <span className="text-[10px] font-medium text-forest/60">
                  {discount > 0 ? `−${formatPrice(discount, locale)}` : "—"}
                </span>
              </div>
            ) : null}

            <div className="mt-4 flex items-baseline justify-between border-t border-border/70 pt-4">
              <span className="text-sm font-semibold text-forest-deep">
                {t("total")}
              </span>
              <span className="text-xl font-bold text-forest">
                {formatPrice(total, locale)}
              </span>
            </div>
            <p className="mt-1 text-right text-[10px] text-muted-foreground">
              {t("steps.payment.description")}
            </p>

            <button
              type="submit"
              disabled={
                busy ||
                status === "loading" ||
                !cart.hydrated ||
                (step === "review" && hasIssues)
              }
              className="mt-4 inline-flex h-11 w-full items-center justify-center gap-2 rounded-full bg-forest text-sm font-semibold text-cream transition-colors hover:bg-forest-deep disabled:cursor-not-allowed disabled:opacity-60"
            >
              {busy ? <Loader2 className="size-4 animate-spin" /> : null}
              {step === "details"
                ? busy
                  ? t("reviewing")
                  : t("continueToReview")
                : busy
                  ? t("placingOrder")
                  : t("placeOrder")}
              {!busy ? <ArrowRight className="size-4" /> : null}
            </button>

            {step === "review" ? (
              <button
                type="button"
                onClick={backToDetails}
                className="mt-2 inline-flex h-10 w-full items-center justify-center gap-1.5 rounded-full text-[11px] font-semibold text-forest/65 transition-colors hover:text-forest"
              >
                <ArrowLeft className="size-3.5" />
                {t("backToDetails")}
              </button>
            ) : (
              <Link
                href="/cart"
                className="mt-2 flex h-10 items-center justify-center rounded-full text-[11px] font-semibold text-forest/65 transition-colors hover:text-forest"
              >
                {t("backToCart")}
              </Link>
            )}

            <div className="mt-4 rounded-2xl bg-forest/5 p-3">
              <p className="flex items-start gap-2 text-[10.5px] leading-5 text-forest/70">
                <Truck className="mt-0.5 size-3.5 shrink-0 text-forest" />
                {t("deliveryTime")}
              </p>
              <p className="mt-1.5 flex items-start gap-2 text-[10.5px] leading-5 text-forest/70">
                <ShieldCheck className="mt-0.5 size-3.5 shrink-0 text-forest" />
                {t("secureNote")}
              </p>
            </div>
          </div>
        </aside>
      </form>
    </div>
  );
}
