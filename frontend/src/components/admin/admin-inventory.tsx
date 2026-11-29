"use client";

import { Boxes, RefreshCw } from "lucide-react";
import { useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminTable,
  useAdminData,
} from "@/components/admin/admin-ui";
import type { AdminInventoryEntry } from "@/lib/api";
import { cn } from "@/lib/utils";

export function AdminInventory() {
  const [lowStock, setLowStock] = useState(false);

  const { data, loading, error, reload } = useAdminData<{
    inventory: AdminInventoryEntry[];
    low_stock_threshold: number;
  }>(`/admin/inventory${lowStock ? "?low_stock=true" : ""}`);

  const inventory = data?.inventory ?? [];
  const threshold = data?.low_stock_threshold ?? 10;

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <p className="flex items-center gap-2 text-[11px] text-muted-foreground">
          <Boxes className="size-4 text-forest" />
          {inventory.length} batch rows · low-stock threshold {threshold}
        </p>
        <div className="flex items-center gap-1.5">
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

      {error ? <AdminError message={error} onRetry={reload} /> : null}

      <AdminPanelCard
        title="Inventory"
        description="Non-expired batch stock by variant. Orders allocate from the earliest expiry first."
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
                        low
                          ? "bg-clay/10 text-clay"
                          : "bg-forest/8 text-forest",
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
                </tr>
              );
            })}
          </AdminTable>
        )}
      </AdminPanelCard>
    </div>
  );
}
