"use client";

import { Loader2, Pencil, Star } from "lucide-react";
import { Fragment, useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminSearch,
  AdminTable,
  Money,
  useAdminData,
} from "@/components/admin/admin-ui";
import { ApiError, type AdminProduct, type PaginatedResponse } from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

type Draft = {
  id: string;
  price: string;
  compare: string;
  status: AdminProduct["status"];
  featured: boolean;
};

const inputClass =
  "h-9 w-full rounded-lg border border-border/80 bg-background px-2.5 text-[11.5px] outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

export function AdminProducts() {
  const [search, setSearch] = useState("");
  const [query, setQuery] = useState("");
  const [draft, setDraft] = useState<Draft | null>(null);
  const [busyId, setBusyId] = useState("");
  const [actionError, setActionError] = useState("");

  const params = new URLSearchParams({ limit: "100" });

  if (query) {
    params.set("q", query);
  }

  const { data, loading, error, reload } = useAdminData<
    PaginatedResponse<"products", AdminProduct>
  >(`/admin/products?${params.toString()}`);

  const products = data?.products ?? [];

  async function patchProduct(id: string, body: Record<string, unknown>) {
    setBusyId(id);
    setActionError("");

    try {
      await authorizedRequest(`/admin/products/${id}`, {
        method: "PATCH",
        body,
      });
      setDraft(null);
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError
          ? caught.message
          : "Could not update this product.",
      );
    } finally {
      setBusyId("");
    }
  }

  function saveDraft() {
    if (!draft) {
      return;
    }

    const price = Number(draft.price);
    const compare = draft.compare.trim() ? Number(draft.compare) : null;

    if (!Number.isFinite(price) || price < 0) {
      setActionError("Enter a valid selling price.");
      return;
    }

    if (compare !== null) {
      if (!Number.isFinite(compare) || compare < 0) {
        setActionError("Enter a valid compare-at price or leave it empty.");
        return;
      }
      if (compare < price) {
        setActionError("Compare-at price must be at least the selling price.");
        return;
      }
    }

    void patchProduct(draft.id, {
      price: Math.round(price * 100),
      compare_at_price: compare === null ? null : Math.round(compare * 100),
      status: draft.status,
      is_featured: draft.featured,
    });
  }

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <p className="text-[11px] text-muted-foreground">
          {data?.total ?? 0} products · prices in BDT
        </p>
        <AdminSearch
          value={search}
          onChange={setSearch}
          onSubmit={() => setQuery(search.trim())}
          placeholder="Product name or slug..."
        />
      </div>

      {actionError ? <AdminError message={actionError} /> : null}
      {error ? <AdminError message={error} onRetry={reload} /> : null}

      <AdminPanelCard
        title="Products"
        description="Update merchandising status, price and featured placement."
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
              "Compare at",
              "Sold",
              "Rating",
              "Featured",
              "Edit",
            ]}
          >
            {products.map((product) => {
              const isBusy = busyId === product.id;
              const isEditing = draft?.id === product.id;

              return (
                <Fragment key={product.id}>
                  <tr className="bg-card">
                    <td className="px-3 py-2.5">
                      <span className="block text-[11.5px] font-semibold text-forest-deep">
                        {product.name}
                      </span>
                      <span className="block text-[10px] text-muted-foreground">
                        {product.slug}
                      </span>
                    </td>
                    <td className="px-3 py-2.5">
                      <select
                        value={product.status}
                        disabled={isBusy}
                        onChange={(event) =>
                          void patchProduct(product.id, {
                            status: event.target.value,
                          })
                        }
                        className="h-8 rounded-full border border-border/70 bg-background px-2.5 text-[10px] font-semibold capitalize text-forest-deep outline-none"
                      >
                        <option value="active">active</option>
                        <option value="draft">draft</option>
                        <option value="archived">archived</option>
                      </select>
                    </td>
                    <td className="whitespace-nowrap px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                      <Money paisa={product.price} />
                    </td>
                    <td className="whitespace-nowrap px-3 py-2.5 text-[11px] text-muted-foreground">
                      <Money paisa={product.compare_at_price} />
                    </td>
                    <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                      {product.sold_count}
                    </td>
                    <td className="whitespace-nowrap px-3 py-2.5 text-[11px] text-muted-foreground">
                      {product.rating.toFixed(1)} ({product.review_count})
                    </td>
                    <td className="px-3 py-2.5">
                      <button
                        type="button"
                        disabled={isBusy}
                        onClick={() =>
                          void patchProduct(product.id, {
                            is_featured: !product.is_featured,
                          })
                        }
                        aria-label={
                          product.is_featured
                            ? "Remove from featured"
                            : "Add to featured"
                        }
                        className={cn(
                          "flex size-7 items-center justify-center rounded-full transition-colors",
                          product.is_featured
                            ? "bg-gold/25 text-forest-deep"
                            : "bg-muted/60 text-muted-foreground hover:text-forest",
                        )}
                      >
                        {isBusy ? (
                          <Loader2 className="size-3.5 animate-spin" />
                        ) : (
                          <Star
                            className={cn(
                              "size-3.5",
                              product.is_featured && "fill-forest-deep",
                            )}
                          />
                        )}
                      </button>
                    </td>
                    <td className="px-3 py-2.5">
                      <button
                        type="button"
                        onClick={() => {
                          setActionError("");
                          setDraft(
                            isEditing
                              ? null
                              : {
                                  id: product.id,
                                  price: String(product.price / 100),
                                  compare: product.compare_at_price
                                    ? String(product.compare_at_price / 100)
                                    : "",
                                  status: product.status,
                                  featured: product.is_featured,
                                },
                          );
                        }}
                        className="flex size-7 items-center justify-center rounded-full text-muted-foreground transition-colors hover:bg-forest/5 hover:text-forest"
                        aria-label={`Edit ${product.name}`}
                      >
                        <Pencil className="size-3.5" />
                      </button>
                    </td>
                  </tr>

                  {isEditing ? (
                    <tr key={`${product.id}-edit`} className="bg-sand/25">
                      <td colSpan={8} className="px-3 py-3">
                        <div className="grid gap-2 sm:grid-cols-[1fr_1fr_1fr_1fr_auto] sm:items-end">
                          <label className="block">
                            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                              Selling price (BDT)
                            </span>
                            <input
                              value={draft.price}
                              onChange={(event) =>
                                setDraft({ ...draft, price: event.target.value })
                              }
                              inputMode="decimal"
                              className={inputClass}
                            />
                          </label>
                          <label className="block">
                            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                              Compare at (BDT)
                            </span>
                            <input
                              value={draft.compare}
                              onChange={(event) =>
                                setDraft({
                                  ...draft,
                                  compare: event.target.value,
                                })
                              }
                              inputMode="decimal"
                              placeholder="Optional"
                              className={inputClass}
                            />
                          </label>
                          <label className="block">
                            <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                              Status
                            </span>
                            <select
                              value={draft.status}
                              onChange={(event) =>
                                setDraft({
                                  ...draft,
                                  status: event.target
                                    .value as AdminProduct["status"],
                                })
                              }
                              className={inputClass}
                            >
                              <option value="active">active</option>
                              <option value="draft">draft</option>
                              <option value="archived">archived</option>
                            </select>
                          </label>
                          <label className="flex h-9 items-center gap-2 text-[10.5px] text-forest-deep">
                            <input
                              type="checkbox"
                              checked={draft.featured}
                              onChange={(event) =>
                                setDraft({
                                  ...draft,
                                  featured: event.target.checked,
                                })
                              }
                              className="size-3.5 accent-forest"
                            />
                            Featured
                          </label>
                          <div className="flex gap-1.5">
                            <button
                              type="button"
                              onClick={saveDraft}
                              disabled={busyId === product.id}
                              className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-60"
                            >
                              {busyId === product.id ? (
                                <Loader2 className="size-3.5 animate-spin" />
                              ) : null}
                              Save
                            </button>
                            <button
                              type="button"
                              onClick={() => setDraft(null)}
                              className="inline-flex h-9 items-center rounded-full border border-border/80 px-3 text-[10.5px] font-semibold text-muted-foreground"
                            >
                              Cancel
                            </button>
                          </div>
                        </div>
                      </td>
                    </tr>
                  ) : null}
                </Fragment>
              );
            })}
          </AdminTable>
        )}
      </AdminPanelCard>
    </div>
  );
}
