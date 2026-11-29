"use client";

import { AlertCircle, Loader2, Plus } from "lucide-react";
import { useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminTable,
  Money,
  useAdminData,
} from "@/components/admin/admin-ui";
import type { AdminCoupon, PaginatedResponse } from "@/lib/api";
import { ApiError } from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

type CouponType = AdminCoupon["type"];

const inputClass =
  "h-9 w-full rounded-xl border border-border/80 bg-background px-3 text-[11.5px] outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

const blankForm = {
  code: "",
  type: "percent" as CouponType,
  value: "10",
  min_order: "1000",
  max_discount: "500",
  description: "",
  first_order_only: false,
  is_active: true,
};

export function AdminCoupons() {
  const [form, setForm] = useState(blankForm);
  const [saving, setSaving] = useState(false);
  const [formError, setFormError] = useState("");
  const [notice, setNotice] = useState("");

  const { data, loading, error, reload } = useAdminData<
    PaginatedResponse<"coupons", AdminCoupon>
  >("/admin/coupons?limit=100");

  const coupons = data?.coupons ?? [];

  function update<K extends keyof typeof form>(
    field: K,
    value: (typeof form)[K],
  ) {
    setForm((current) => ({ ...current, [field]: value }));
    if (formError) {
      setFormError("");
    }
    if (notice) {
      setNotice("");
    }
  }

  async function handleCreate(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setFormError("");
    setNotice("");

    const code = form.code.trim().toUpperCase();
    const description = form.description.trim();
    const numericValue = Number(form.value);
    const minOrder = Number(form.min_order || "0");
    const maxDiscount = form.max_discount.trim()
      ? Number(form.max_discount)
      : null;

    if (!/^[A-Z0-9_-]{2,40}$/.test(code)) {
      setFormError("Use 2–40 letters, digits, underscores or hyphens.");
      return;
    }

    if (!Number.isFinite(numericValue) || numericValue < 0) {
      setFormError("Enter a valid coupon value.");
      return;
    }

    if (form.type === "percent" && (numericValue < 1 || numericValue > 100)) {
      setFormError("A percentage coupon must be between 1 and 100.");
      return;
    }

    if (form.type === "fixed" && numericValue < 1) {
      setFormError("A fixed coupon must be at least INR 1.");
      return;
    }

    if (!Number.isFinite(minOrder) || minOrder < 0) {
      setFormError("Enter a valid minimum order.");
      return;
    }

    if (maxDiscount !== null && (!Number.isFinite(maxDiscount) || maxDiscount < 0)) {
      setFormError("Enter a valid maximum discount or leave it empty.");
      return;
    }

    setSaving(true);

    try {
      await authorizedRequest("/admin/coupons", {
        method: "POST",
        body: {
          code,
          type: form.type,
          value:
            form.type === "percent"
              ? Math.round(numericValue)
              : form.type === "fixed"
                ? Math.round(numericValue * 100)
                : 0,
          min_order: Math.round(minOrder * 100),
          max_discount:
            maxDiscount === null ? null : Math.round(maxDiscount * 100),
          ...(description ? { description } : {}),
          first_order_only: form.first_order_only,
          is_active: form.is_active,
        },
      });
      setForm((current) => ({
        ...blankForm,
        type: current.type,
      }));
      setNotice("Coupon created.");
      await reload();
    } catch (caught) {
      setFormError(
        caught instanceof ApiError
          ? caught.message
          : "Could not create this coupon.",
      );
    } finally {
      setSaving(false);
    }
  }

  return (
    <div className="space-y-3">
      {error ? <AdminError message={error} onRetry={reload} /> : null}

      <AdminPanelCard
        title="Create coupon"
        description="Percent, fixed amount or free delivery. Values are stored in INR."
      >
        <form onSubmit={handleCreate} noValidate className="grid gap-2.5 sm:grid-cols-2 lg:grid-cols-4">
          <label className="block">
            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
              Code
            </span>
            <input
              value={form.code}
              onChange={(event) => update("code", event.target.value.toUpperCase())}
              placeholder="WELCOME10"
              className={inputClass}
              required
            />
          </label>
          <label className="block">
            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
              Type
            </span>
            <select
              value={form.type}
              onChange={(event) => {
                const type = event.target.value as CouponType;
                update("type", type);
                if (type === "free_shipping") {
                  update("value", "0");
                }
              }}
              className={inputClass}
            >
              <option value="percent">Percent discount</option>
              <option value="fixed">Fixed amount (INR)</option>
              <option value="free_shipping">Free delivery</option>
            </select>
          </label>
          <label className="block">
            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
              {form.type === "percent" ? "Percent" : "Value (INR)"}
            </span>
            <input
              value={form.value}
              onChange={(event) => update("value", event.target.value)}
              inputMode="decimal"
              disabled={form.type === "free_shipping"}
              className={cn(inputClass, "disabled:opacity-50")}
              required
            />
          </label>
          <label className="block">
            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
              Minimum order (INR)
            </span>
            <input
              value={form.min_order}
              onChange={(event) => update("min_order", event.target.value)}
              inputMode="decimal"
              className={inputClass}
            />
          </label>
          <label className="block">
            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
              Max discount (INR)
            </span>
            <input
              value={form.max_discount}
              onChange={(event) => update("max_discount", event.target.value)}
              inputMode="decimal"
              placeholder="Optional"
              className={inputClass}
            />
          </label>
          <label className="block sm:col-span-2">
            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
              Description
            </span>
            <input
              value={form.description}
              onChange={(event) => update("description", event.target.value)}
              placeholder="10% off a first order of INR 1,000 or more"
              maxLength={200}
              className={inputClass}
            />
          </label>
          <div className="flex flex-wrap items-center gap-3 text-[10.5px] text-forest-deep sm:col-span-2 lg:col-span-1">
            <label className="flex items-center gap-1.5">
              <input
                type="checkbox"
                checked={form.first_order_only}
                onChange={(event) =>
                  update("first_order_only", event.target.checked)
                }
                className="size-3.5 accent-forest"
              />
              First order only
            </label>
            <label className="flex items-center gap-1.5">
              <input
                type="checkbox"
                checked={form.is_active}
                onChange={(event) => update("is_active", event.target.checked)}
                className="size-3.5 accent-forest"
              />
              Active
            </label>
          </div>
          <div className="flex flex-col justify-end gap-1.5 sm:col-span-2 lg:col-span-4">
            {formError ? (
              <p className="flex items-center gap-1.5 text-[10.5px] font-medium text-clay">
                <AlertCircle className="size-3.5" />
                {formError}
              </p>
            ) : null}
            {notice ? (
              <p className="text-[10.5px] font-medium text-forest">{notice}</p>
            ) : null}
            <div>
              <button
                type="submit"
                disabled={saving}
                className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream transition-colors hover:bg-forest-deep disabled:opacity-60"
              >
                {saving ? (
                  <Loader2 className="size-3.5 animate-spin" />
                ) : (
                  <Plus className="size-3.5" />
                )}
                Create coupon
              </button>
            </div>
          </div>
        </form>
      </AdminPanelCard>

      <AdminPanelCard
        title="Coupons"
        description={`${data?.total ?? 0} coupons configured.`}
      >
        {loading && coupons.length === 0 ? (
          <AdminLoading label="Loading coupons..." />
        ) : coupons.length === 0 ? (
          <p className="rounded-xl bg-sand/40 px-4 py-8 text-center text-[11.5px] text-muted-foreground">
            No coupons yet.
          </p>
        ) : (
          <AdminTable
            headings={[
              "Code",
              "Type",
              "Value",
              "Min order",
              "Redemptions",
              "First order",
              "Active",
              "Created",
            ]}
          >
            {coupons.map((coupon) => (
              <tr key={coupon.id} className="bg-card">
                <td className="whitespace-nowrap px-3 py-2.5 font-mono text-[11px] font-semibold text-forest-deep">
                  {coupon.code}
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[10.5px] capitalize text-muted-foreground">
                  {coupon.type.replaceAll("_", " ")}
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                  {coupon.type === "percent" ? (
                    `${coupon.value}%`
                  ) : coupon.type === "fixed" ? (
                    <Money paisa={coupon.value} />
                  ) : (
                    "Free delivery"
                  )}
                  {coupon.max_discount !== null &&
                  coupon.type === "percent" ? (
                    <span className="ml-1 text-[9.5px] font-normal text-muted-foreground">
                      max <Money paisa={coupon.max_discount} />
                    </span>
                  ) : null}
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[11px] text-muted-foreground">
                  <Money paisa={coupon.min_order} />
                </td>
                <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                  {coupon.redemption_count ?? 0}
                </td>
                <td className="px-3 py-2.5 text-[10.5px] text-muted-foreground">
                  {coupon.first_order_only ? "Yes" : "No"}
                </td>
                <td className="px-3 py-2.5">
                  <span
                    className={cn(
                      "rounded-full px-2 py-0.5 text-[9px] font-bold uppercase tracking-[0.08em]",
                      coupon.is_active
                        ? "bg-forest/8 text-forest"
                        : "bg-muted text-muted-foreground",
                    )}
                  >
                    {coupon.is_active ? "active" : "inactive"}
                  </span>
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[10.5px] text-muted-foreground">
                  {new Date(coupon.created_at).toLocaleDateString("en-GB", {
                    day: "2-digit",
                    month: "short",
                    year: "numeric",
                  })}
                </td>
              </tr>
            ))}
          </AdminTable>
        )}
      </AdminPanelCard>
    </div>
  );
}
