"use client";

import { Loader2, Plus, Trash2 } from "lucide-react";
import { useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminTable,
  useAdminData,
} from "@/components/admin/admin-ui";
import { revalidateStoreCatalog } from "@/app/actions";
import { ApiError, type AdminCategory } from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const inputClass =
  "h-9 w-full rounded-xl border border-border/80 bg-background px-3 text-[11.5px] outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

const textareaClass =
  "w-full rounded-xl border border-border/80 bg-background px-3 py-2 text-[11.5px] leading-5 outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

type CategoryDraft = {
  id?: string;
  slug: string;
  name_bn: string;
  name_en: string;
  description_bn: string;
  description_en: string;
  image_url: string;
  sort_order: string;
  is_active: boolean;
};

const emptyDraft: CategoryDraft = {
  slug: "",
  name_bn: "",
  name_en: "",
  description_bn: "",
  description_en: "",
  image_url: "",
  sort_order: "0",
  is_active: true,
};

function fillCategory(category: AdminCategory | null): CategoryDraft {
  if (!category) {
    return { ...emptyDraft };
  }

  return {
    id: category.id,
    slug: category.slug,
    name_bn: category.name_bn,
    name_en: category.name_en,
    description_bn: category.description_bn,
    description_en: category.description_en,
    image_url: category.image_url,
    sort_order: String(category.sort_order),
    is_active: category.is_active,
  };
}

export function AdminCategories() {
  const [draft, setDraft] = useState<CategoryDraft | null>(null);
  const [saving, setSaving] = useState(false);
  const [actionError, setActionError] = useState("");
  const [notice, setNotice] = useState("");

  const { data, loading, error, reload } = useAdminData<{
    categories: AdminCategory[];
    total: number;
  }>("/admin/categories");

  const categories = data?.categories ?? [];

  async function save() {
    if (!draft) {
      return;
    }

    setSaving(true);
    setActionError("");
    setNotice("");

    try {
      const body = {
        slug: draft.slug.trim(),
        name_bn: draft.name_bn.trim(),
        name_en: draft.name_en.trim(),
        description_bn: draft.description_bn.trim(),
        description_en: draft.description_en.trim(),
        image_url: draft.image_url.trim(),
        sort_order: Number(draft.sort_order || "0"),
        is_active: draft.is_active,
      };

      if (draft.id) {
        await authorizedRequest(`/admin/categories/${draft.id}`, {
          method: "PATCH",
          body,
        });
      } else {
        await authorizedRequest("/admin/categories", { method: "POST", body });
      }

      setDraft(null);
      setNotice("Category saved.");
      await reload();
      await revalidateStoreCatalog();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not save the category.",
      );
    } finally {
      setSaving(false);
    }
  }

  async function remove(category: AdminCategory) {
    if (!window.confirm(`Delete category "${category.name_en}"?`)) {
      return;
    }

    setActionError("");
    setNotice("");

    try {
      await authorizedRequest(`/admin/categories/${category.id}`, {
        method: "DELETE",
      });
      setNotice("Category deleted.");
      await reload();
      await revalidateStoreCatalog();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not delete the category.",
      );
    }
  }

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <p className="text-[11px] text-muted-foreground">
          {data?.total ?? 0} categories
        </p>
        <button
          type="button"
          onClick={() => {
            setActionError("");
            setDraft({ ...emptyDraft });
          }}
          className="inline-flex h-8 items-center gap-1 rounded-full bg-forest px-3 text-[10px] font-semibold text-cream hover:bg-forest-deep"
        >
          <Plus className="size-3" />
          New category
        </button>
      </div>

      {actionError ? <AdminError message={actionError} /> : null}
      {error ? <AdminError message={error} onRetry={reload} /> : null}
      {notice ? (
        <p className="rounded-xl bg-forest/8 px-3 py-2 text-[10.5px] font-medium text-forest">
          {notice}
        </p>
      ) : null}

      {draft ? (
        <AdminPanelCard
          title={draft.id ? "Edit category" : "New category"}
          description="These categories power the shop filters, category pages and product assignment."
        >
          <div className="grid gap-2 sm:grid-cols-2">
            <label className="block">
              <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                Slug
              </span>
              <input
                value={draft.slug}
                onChange={(event) =>
                  setDraft({ ...draft, slug: event.target.value.toLowerCase() })
                }
                placeholder="e.g. baby-care"
                className={inputClass}
              />
            </label>
            <label className="block">
              <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                Sort order
              </span>
              <input
                value={draft.sort_order}
                onChange={(event) =>
                  setDraft({ ...draft, sort_order: event.target.value })
                }
                inputMode="numeric"
                className={inputClass}
              />
            </label>
            <label className="block">
              <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                Name (English)
              </span>
              <input
                value={draft.name_en}
                onChange={(event) =>
                  setDraft({ ...draft, name_en: event.target.value })
                }
                className={inputClass}
              />
            </label>
            <label className="block">
              <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                Name (Bangla)
              </span>
              <input
                value={draft.name_bn}
                onChange={(event) =>
                  setDraft({ ...draft, name_bn: event.target.value })
                }
                className={inputClass}
              />
            </label>
            <label className="block">
              <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                Description (English)
              </span>
              <textarea
                value={draft.description_en}
                onChange={(event) =>
                  setDraft({ ...draft, description_en: event.target.value })
                }
                className={cn(textareaClass, "h-16")}
              />
            </label>
            <label className="block">
              <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                Description (Bangla)
              </span>
              <textarea
                value={draft.description_bn}
                onChange={(event) =>
                  setDraft({ ...draft, description_bn: event.target.value })
                }
                className={cn(textareaClass, "h-16")}
              />
            </label>
            <label className="block sm:col-span-2">
              <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                Image URL (optional)
              </span>
              <input
                value={draft.image_url}
                onChange={(event) =>
                  setDraft({ ...draft, image_url: event.target.value })
                }
                className={inputClass}
              />
            </label>
            <label className="flex items-center gap-2 text-[10px] text-forest-deep">
              <input
                type="checkbox"
                checked={draft.is_active}
                onChange={(event) =>
                  setDraft({ ...draft, is_active: event.target.checked })
                }
                className="size-3.5 accent-forest"
              />
              Active on the storefront
            </label>
          </div>

          <div className="mt-3 flex gap-2">
            <button
              type="button"
              onClick={() => void save()}
              disabled={saving}
              className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-60"
            >
              {saving ? <Loader2 className="size-3.5 animate-spin" /> : null}
              Save category
            </button>
            <button
              type="button"
              onClick={() => setDraft(null)}
              className="inline-flex h-9 items-center rounded-full border border-border/70 px-4 text-[10.5px] font-semibold text-muted-foreground"
            >
              Cancel
            </button>
          </div>
        </AdminPanelCard>
      ) : null}

      <AdminPanelCard
        title="Categories"
        description="Create, rename, activate/deactivate or delete categories."
      >
        {loading && categories.length === 0 ? (
          <AdminLoading label="Loading categories..." />
        ) : categories.length === 0 ? (
          <p className="rounded-xl bg-sand/40 px-4 py-8 text-center text-[11.5px] text-muted-foreground">
            No categories yet.
          </p>
        ) : (
          <AdminTable
            headings={["Category", "Slug", "Products", "Sort", "Active", "Actions"]}
          >
            {categories.map((category) => (
              <tr key={category.id} className="bg-card">
                <td className="px-3 py-2.5">
                  <span className="block text-[11.5px] font-semibold text-forest-deep">
                    {category.name_en}
                  </span>
                  <span className="block text-[10px] text-muted-foreground">
                    {category.name_bn}
                  </span>
                </td>
                <td className="px-3 py-2.5 font-mono text-[10.5px] text-muted-foreground">
                  {category.slug}
                </td>
                <td className="px-3 py-2.5 text-[11px] text-forest-deep">
                  {category.product_count}
                </td>
                <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                  {category.sort_order}
                </td>
                <td className="px-3 py-2.5">
                  <span
                    className={cn(
                      "rounded-full px-2 py-0.5 text-[9px] font-bold uppercase",
                      category.is_active
                        ? "bg-forest/8 text-forest"
                        : "bg-muted text-muted-foreground",
                    )}
                  >
                    {category.is_active ? "active" : "inactive"}
                  </span>
                </td>
                <td className="px-3 py-2.5">
                  <div className="flex gap-1">
                    <button
                      type="button"
                      onClick={() => {
                        setActionError("");
                        setDraft(fillCategory(category));
                      }}
                      className="rounded-full bg-forest/8 px-2 py-1 text-[9px] font-semibold text-forest"
                    >
                      Edit
                    </button>
                    <button
                      type="button"
                      onClick={() => void remove(category)}
                      disabled={category.product_count > 0}
                      title={
                        category.product_count > 0
                          ? "Move products out of this category before deleting"
                          : "Delete category"
                      }
                      className="flex size-7 items-center justify-center rounded-full bg-clay/10 text-clay disabled:cursor-not-allowed disabled:opacity-35"
                      aria-label="Delete category"
                    >
                      <Trash2 className="size-3" />
                    </button>
                  </div>
                </td>
              </tr>
            ))}
          </AdminTable>
        )}
      </AdminPanelCard>
    </div>
  );
}
