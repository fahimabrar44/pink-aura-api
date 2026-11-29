"use client";

import { Pencil, Plus, Star } from "lucide-react";
import { useState } from "react";

import { AdminProductEditor } from "@/components/admin/admin-product-editor";
import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminSearch,
  AdminTable,
  Money,
  useAdminData,
} from "@/components/admin/admin-ui";
import type { AdminProduct, PaginatedResponse } from "@/lib/api";
import { cn } from "@/lib/utils";

export function AdminProducts() {
  const [search, setSearch] = useState("");
  const [query, setQuery] = useState("");
  const [editor, setEditor] = useState<string | "new" | null>(null);

  const params = new URLSearchParams({ limit: "100" });

  if (query) {
    params.set("q", query);
  }

  const { data, loading, error, reload } = useAdminData<
    PaginatedResponse<"products", AdminProduct>
  >(`/admin/products?${params.toString()}`);

  const products = data?.products ?? [];

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <div className="flex items-center gap-2">
          <p className="text-[11px] text-muted-foreground">
            {data?.total ?? 0} products · prices in INR
          </p>
          <button
            type="button"
            onClick={() => setEditor("new")}
            className="inline-flex h-8 items-center gap-1 rounded-full bg-forest px-3 text-[10px] font-semibold text-cream hover:bg-forest-deep"
          >
            <Plus className="size-3" />
            New product
          </button>
        </div>
        <AdminSearch
          value={search}
          onChange={setSearch}
          onSubmit={() => setQuery(search.trim())}
          placeholder="Product name or slug..."
        />
      </div>

      {error ? <AdminError message={error} onRetry={reload} /> : null}

      <AdminPanelCard
        title="Products"
        description="Create, edit, archive and manage product variants and stock."
      >
        {loading && products.length === 0 ? (
          <AdminLoading label="Loading products..." />
        ) : products.length === 0 ? (
          <p className="rounded-xl bg-sand/40 px-4 py-8 text-center text-[11.5px] text-muted-foreground">
            No products match this search.
          </p>
        ) : (
          <AdminTable
            headings={[
              "Product",
              "Status",
              "Price",
              "Stock",
              "Sold",
              "Featured",
              "Edit",
            ]}
          >
            {products.map((product) => (
              <tr key={product.id} className="bg-card">
                <td className="px-3 py-2.5">
                  <span className="block text-[11.5px] font-semibold text-forest-deep">
                    {product.name}
                  </span>
                  <span className="block text-[10px] text-muted-foreground">
                    {product.slug}
                  </span>
                </td>
                <td className="px-3 py-2.5">
                  <span
                    className={cn(
                      "rounded-full px-2 py-0.5 text-[9px] font-bold uppercase tracking-[0.08em]",
                      product.status === "active"
                        ? "bg-forest/8 text-forest"
                        : "bg-muted text-muted-foreground",
                    )}
                  >
                    {product.status}
                  </span>
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                  <Money paisa={product.price} />
                </td>
                <td className="px-3 py-2.5">
                  <span
                    className={cn(
                      "rounded-full px-2 py-0.5 text-[10px] font-bold",
                      product.stock_available > 10
                        ? "bg-forest/8 text-forest"
                        : "bg-clay/10 text-clay",
                    )}
                  >
                    {product.stock_available}
                  </span>
                </td>
                <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                  {product.sold_count}
                </td>
                <td className="px-3 py-2.5">
                  <Star
                    className={cn(
                      "size-3.5",
                      product.is_featured
                        ? "fill-forest text-forest"
                        : "text-muted-foreground/40",
                    )}
                  />
                </td>
                <td className="px-3 py-2.5">
                  <button
                    type="button"
                    onClick={() => setEditor(product.id)}
                    className="flex size-7 items-center justify-center rounded-full text-muted-foreground transition-colors hover:bg-forest/5 hover:text-forest"
                    aria-label={`Edit ${product.name}`}
                  >
                    <Pencil className="size-3.5" />
                  </button>
                </td>
              </tr>
            ))}
          </AdminTable>
        )}
      </AdminPanelCard>

      {editor ? (
        <AdminProductEditor
          productId={editor === "new" ? undefined : editor}
          onClose={() => setEditor(null)}
          onSaved={reload}
        />
      ) : null}
    </div>
  );
}
