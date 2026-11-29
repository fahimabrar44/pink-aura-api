"use client";

import { Boxes, Loader2, Plus, RefreshCw, X } from "lucide-react";
import { useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminTable,
  useAdminData,
} from "@/components/admin/admin-ui";
import { ApiError, type AdminInventoryEntry } from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const inputClass =
  "h-9 w-full rounded-xl border border-border/80 bg-background px-3 text-[11.5px] outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

type InventoryResponse = {
  inventory: AdminInventoryEntry[];
  low_stock_threshold: number;
};

export function AdminInventory() {
  const [lowStock, setLowStock] = useState(false);
  const [receiving, setReceiving] = useState(false);
  const [actionError, setActionError] = useState("");
  const [busy, setBusy] = useState(false);
  const [receive, setReceive] = useState({
    variant_id: "",
    batch_no: "",
    quantity: "",
    expiry_date: "",
    mfg_date: "",
  });

  const { data, loading, error, reload } = useAdminData<InventoryResponse>(
    `/admin/inventory${lowStock ? "?low_stock=true" : ""}`,
  );

  const inventory = data?.inventory ?? [];
  const threshold = data?.low_stock_threshold ?? 10;
  const variants = Array.from(
    new Map(
      inventory.map((entry) => [
        entry.variant_id,
        {
          id: entry.variant_id,
          label: `${entry.product_name} · ${entry.variant_name} (${entry.sku})`,
        },
      ]),
    ).values(),
  );

  function openReceive() {
    setReceive({
      variant_id: variants[0]?.id ?? "",
      batch_no: "",
      quantity: "",
      expiry_date: "",
      mfg_date: "",
    });
    setActionError("");
    setReceiving(true);
  }

  async function submitReceive() {
    setBusy(true);
    setActionError("");

    try {
      await authorizedRequest("/admin/inventory", {
        method: "POST",
        body: {
          variant_id: receive.variant_id,
          batch_no: receive.batch_no,
          quantity: Number(receive.quantity),
          expiry_date: receive.expiry_date || undefined,
          mfg_date: receive.mfg_date || undefined,
        },
      });
      setReceiving(false);
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not receive stock.",
      );
    } finally {
      setBusy(false);
    }
  }

  async function adjust(entry: AdminInventoryEntry) {
    const delta = window.prompt(
      `Adjust stock for ${entry.product_name} (${entry.batch_no}). Use +10 or -5:`,
    );

    if (!delta) {
      return;
    }

    setActionError("");

    try {
      await authorizedRequest("/admin/inventory/adjust", {
        method: "POST",
        body: {
          batch_id: entry.batch_id,
          quantity_delta: Number(delta),
          reason: "Admin inventory adjustment",
        },
      });
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not adjust this batch.",
      );
    }
  }

  async function editExpiry(entry: AdminInventoryEntry) {
    const expiry = window.prompt(
      "Expiry date (YYYY-MM-DD, leave empty to clear):",
      entry.expiry_date ?? "",
    );

    if (expiry === null) {
      return;
    }

    setActionError("");

    try {
      await authorizedRequest(`/admin/inventory/${entry.batch_id}`, {
        method: "PATCH",
        body: { expiry_date: expiry },
      });
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not update this batch.",
      );
    }
  }

  async function removeBatch(entry: AdminInventoryEntry) {
    if (!entry.batch_id || !window.confirm(`Delete batch ${entry.batch_no}?`)) {
      return;
    }

    setActionError("");

    try {
      await authorizedRequest(`/admin/inventory/${entry.batch_id}`, {
        method: "DELETE",
      });
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not delete this batch.",
      );
    }
  }

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <p className="flex items-center gap-2 text-[11px] text-muted-foreground">
          <Boxes className="size-4 text-forest" />
          {inventory.length} batch rows · low-stock threshold {threshold}
        </p>
        <div className="flex flex-wrap items-center gap-1.5">
          <button
            type="button"
            onClick={openReceive}
            className="inline-flex h-9 items-center gap-1 rounded-full bg-forest px-3.5 text-[10.5px] font-semibold text-cream hover:bg-forest-deep"
          >
            <Plus className="size-3" />
            Receive stock
          </button>
          <button
            type="button"
            onClick={() => setLowStock((value) => !value)}
            className={cn(
              "h-9 rounded-full px-4 text-[10.5px] font-semibold transition-colors",
              lowStock
                ? "bg-clay text-cream"
                : "border border-border/70 bg-card text-forest/70 hover:text-forest",
            )}
          >
            Low stock only
          </button>
          <button
            type="button"
            onClick={() => void reload()}
            className="flex size-9 items-center justify-center rounded-full border border-border/70 bg-card text-forest/65 transition-colors hover:text-forest"
            aria-label="Refresh inventory"
          >
            <RefreshCw className="size-3.5" />
          </button>
        </div>
      </div>

      {actionError ? <AdminError message={actionError} /> : null}
      {error ? <AdminError message={error} onRetry={reload} /> : null}

      <AdminPanelCard
        title="Inventory"
        description="Receive stock, adjust quantities, edit expiry dates and inspect batches."
      >
        {loading && inventory.length === 0 ? (
          <AdminLoading label="Loading inventory..." />
        ) : inventory.length === 0 ? (
          <p className="rounded-xl bg-sand/40 px-4 py-8 text-center text-[11.5px] text-muted-foreground">
            No inventory rows match this filter.
          </p>
        ) : (
          <AdminTable
            headings={[
              "Product",
              "SKU",
              "Variant",
              "Batch",
              "Expiry",
              "Batch qty",
              "Variant stock",
              "Actions",
            ]}
          >
            {inventory.map((entry, index) => {
              const low = entry.variant_stock <= threshold;

              return (
                <tr
                  key={`${entry.variant_id}-${entry.batch_id ?? "none"}-${index}`}
                  className="bg-card"
                >
                  <td className="px-3 py-2.5">
                    <span className="block text-[11.5px] font-semibold text-forest-deep">
                      {entry.product_name}
                    </span>
                    <span className="block text-[10px] text-muted-foreground">
                      {entry.product_slug}
                    </span>
                  </td>
                  <td className="whitespace-nowrap px-3 py-2.5 font-mono text-[10.5px] text-muted-foreground">
                    {entry.sku}
                  </td>
                  <td className="whitespace-nowrap px-3 py-2.5 text-[11px] text-muted-foreground">
                    {entry.variant_name}
                  </td>
                  <td className="whitespace-nowrap px-3 py-2.5 font-mono text-[10.5px] text-muted-foreground">
                    {entry.batch_no ?? "—"}
                  </td>
                  <td className="whitespace-nowrap px-3 py-2.5 text-[10.5px] text-muted-foreground">
                    {entry.expiry_date ?? "No expiry"}
                  </td>
                  <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                    {entry.qty_remaining}
                  </td>
                  <td className="px-3 py-2.5">
                    <span
                      className={cn(
                        "inline-flex min-w-12 items-center justify-center rounded-full px-2 py-0.5 text-[10.5px] font-bold",
                        low ? "bg-clay/10 text-clay" : "bg-forest/8 text-forest",
                      )}
                    >
                      {entry.variant_stock}
                    </span>
                    {low ? (
                      <span className="ml-1.5 text-[9px] font-semibold uppercase tracking-[0.08em] text-clay">
                        Low
                      </span>
                    ) : null}
                  </td>
                  <td className="px-3 py-2.5">
                    {entry.batch_id ? (
                      <div className="flex flex-wrap gap-1">
                        <button
                          type="button"
                          onClick={() => void adjust(entry)}
                          className="rounded-full bg-forest/8 px-2 py-1 text-[9px] font-semibold text-forest"
                        >
                          Adjust
                        </button>
                        <button
                          type="button"
                          onClick={() => void editExpiry(entry)}
                          className="rounded-full bg-forest/8 px-2 py-1 text-[9px] font-semibold text-forest"
                        >
                          Expiry
                        </button>
                        <button
                          type="button"
                          onClick={() => void removeBatch(entry)}
                          className="rounded-full bg-clay/10 px-2 py-1 text-[9px] font-semibold text-clay"
                        >
                          Delete
                        </button>
                      </div>
                    ) : (
                      <span className="text-[10px] text-muted-foreground">—</span>
                    )}
                  </td>
                </tr>
              );
            })}
          </AdminTable>
        )}
      </AdminPanelCard>

      {receiving ? (
        <div className="fixed inset-0 z-[70] flex items-end justify-center bg-forest-deep/55 p-0 backdrop-blur-sm sm:items-center sm:p-6">
          <div className="w-full max-w-lg rounded-t-[2rem] bg-background p-5 shadow-2xl sm:rounded-[2rem]">
            <div className="flex items-center justify-between gap-3">
              <div>
                <p className="text-[9.5px] font-bold uppercase tracking-[0.18em] text-clay">
                  Inventory
                </p>
                <h2 className="font-display text-xl font-semibold text-forest-deep">
                  Receive stock
                </h2>
              </div>
              <button
                type="button"
                onClick={() => setReceiving(false)}
                className="flex size-8 items-center justify-center rounded-full border border-border/70 text-muted-foreground"
                aria-label="Close receive stock"
              >
                <X className="size-4" />
              </button>
            </div>

            <div className="mt-4 grid gap-2.5">
              <label className="block">
                <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                  Variant
                </span>
                <select
                  value={receive.variant_id}
                  onChange={(event) =>
                    setReceive({ ...receive, variant_id: event.target.value })
                  }
                  className={inputClass}
                >
                  {variants.map((variant) => (
                    <option key={variant.id} value={variant.id}>
                      {variant.label}
                    </option>
                  ))}
                </select>
              </label>
              <div className="grid gap-2 sm:grid-cols-2">
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Batch number
                  </span>
                  <input
                    value={receive.batch_no}
                    onChange={(event) =>
                      setReceive({ ...receive, batch_no: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Quantity
                  </span>
                  <input
                    value={receive.quantity}
                    onChange={(event) =>
                      setReceive({ ...receive, quantity: event.target.value })
                    }
                    inputMode="numeric"
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Expiry date
                  </span>
                  <input
                    value={receive.expiry_date}
                    onChange={(event) =>
                      setReceive({ ...receive, expiry_date: event.target.value })
                    }
                    placeholder="YYYY-MM-DD"
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Manufacture date
                  </span>
                  <input
                    value={receive.mfg_date}
                    onChange={(event) =>
                      setReceive({ ...receive, mfg_date: event.target.value })
                    }
                    placeholder="YYYY-MM-DD"
                    className={inputClass}
                  />
                </label>
              </div>
            </div>

            {actionError ? <AdminError message={actionError} /> : null}

            <button
              type="button"
              onClick={() => void submitReceive()}
              disabled={busy}
              className="mt-4 inline-flex h-10 w-full items-center justify-center gap-2 rounded-full bg-forest text-[11px] font-semibold text-cream disabled:opacity-60"
            >
              {busy ? <Loader2 className="size-4 animate-spin" /> : <Plus className="size-4" />}
              Receive batch
            </button>
          </div>
        </div>
      ) : null}
    </div>
  );
}
