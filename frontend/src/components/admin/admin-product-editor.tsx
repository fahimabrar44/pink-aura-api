"use client";

/* eslint-disable @next/next/no-img-element */

import { ArrowLeft, ArrowRight, ImagePlus, Loader2, Plus, Star, Trash2, X } from "lucide-react";
import { useEffect, useRef, useState } from "react";

import {
  ApiError,
  apiRequest,
  type AdminProductDetail,
  type AdminProductImage,
  type AdminProductVariant,
} from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { cloudinaryConfigured, uploadProductImage } from "@/lib/cloudinary";
import { cn } from "@/lib/utils";

const inputClass =
  "h-9 w-full rounded-xl border border-border/80 bg-background px-3 text-[11.5px] outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

const textareaClass =
  "w-full rounded-xl border border-border/80 bg-background px-3 py-2 text-[11.5px] leading-5 outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

type CategoryOption = {
  id: string;
  slug: string;
  name: { bn: string; en: string };
};

type ProductForm = {
  category_id: string;
  name_bn: string;
  name_en: string;
  slug: string;
  sku_base: string;
  short_description_bn: string;
  short_description_en: string;
  description_bn: string;
  description_en: string;
  size_bn: string;
  size_en: string;
  pack_label: string;
  price: string;
  compare_at_price: string;
  cost_price: string;
  status: "draft" | "active" | "archived";
  is_featured: boolean;
  badge: string;
  tone: string;
  kind: string;
  seo_title: string;
  seo_description: string;
  highlights_bn: string;
  highlights_en: string;
  variant_name: string;
  variant_sku: string;
  stock_quantity: string;
  batch_no: string;
  expiry_date: string;
};

type ProductImageDraft = {
  id?: string;
  url: string;
  public_id: string;
  alt_text: string;
  is_primary: boolean;
};

type PendingUpload = {
  id: string;
  name: string;
};

const blankForm: ProductForm = {
  category_id: "",
  name_bn: "",
  name_en: "",
  slug: "",
  sku_base: "",
  short_description_bn: "",
  short_description_en: "",
  description_bn: "",
  description_en: "",
  size_bn: "",
  size_en: "",
  pack_label: "",
  price: "",
  compare_at_price: "",
  cost_price: "",
  status: "active",
  is_featured: false,
  badge: "",
  tone: "sage",
  kind: "bottle",
  seo_title: "",
  seo_description: "",
  highlights_bn: "",
  highlights_en: "",
  variant_name: "Default",
  variant_sku: "",
  stock_quantity: "0",
  batch_no: "",
  expiry_date: "",
};

function toForm(product: AdminProductDetail): ProductForm {
  return {
    category_id: product.category_id,
    name_bn: product.name.bn,
    name_en: product.name.en,
    slug: product.slug,
    sku_base: product.sku_base,
    short_description_bn: product.short_description.bn,
    short_description_en: product.short_description.en,
    description_bn: product.description.bn,
    description_en: product.description.en,
    size_bn: product.size.bn,
    size_en: product.size.en,
    pack_label: product.pack_label,
    price: String(product.price / 100),
    compare_at_price:
      product.compare_at_price === null ? "" : String(product.compare_at_price / 100),
    cost_price: product.cost_price === null ? "" : String(product.cost_price / 100),
    status: product.status,
    is_featured: product.is_featured,
    badge: product.badge ?? "",
    tone: product.tone ?? "sage",
    kind: product.kind ?? "bottle",
    seo_title: product.seo_title ?? "",
    seo_description: product.seo_description ?? "",
    highlights_bn: (product.highlights.bn ?? []).join("\n"),
    highlights_en: (product.highlights.en ?? []).join("\n"),
    variant_name: "",
    variant_sku: "",
    stock_quantity: "0",
    batch_no: "",
    expiry_date: "",
  };
}

function lines(text: string) {
  return text
    .split("\n")
    .map((value) => value.trim())
    .filter(Boolean);
}

function toImages(product: AdminProductDetail): ProductImageDraft[] {
  const rows: AdminProductImage[] =
    product.images && product.images.length > 0
      ? product.images
      : product.image_url
        ? [
            {
              url: product.image_url,
              public_id: "",
              alt_text: product.name.en || "Product image",
              sort_order: 0,
              is_primary: true,
            },
          ]
        : [];

  return rows.map((image) => ({
    id: image.id,
    url: image.url,
    public_id: image.public_id ?? "",
    alt_text: image.alt_text ?? "",
    is_primary: Boolean(image.is_primary),
  }));
}

function normalizeImages(images: ProductImageDraft[]): ProductImageDraft[] {
  if (images.length === 0) {
    return [];
  }

  const primaryIndex = images.findIndex((image) => image.is_primary);
  const chosen = primaryIndex >= 0 ? primaryIndex : 0;

  return images.map((image, index) => ({
    ...image,
    is_primary: index === chosen,
  }));
}

function imagePayload(images: ProductImageDraft[]) {
  return images.map((image, index) => ({
    url: image.url,
    public_id: image.public_id,
    alt_text: image.alt_text,
    sort_order: index,
    is_primary: image.is_primary,
  }));
}

function bdt(value: string, required = false) {
  const parsed = Number(value);

  if (!Number.isFinite(parsed) || parsed < 0) {
    throw new Error("Enter a valid INR amount.");
  }

  if (required && parsed <= 0) {
    throw new Error("Enter a price greater than zero.");
  }

  return Math.round(parsed * 100);
}

export function AdminProductEditor({
  productId,
  onClose,
  onSaved,
}: {
  productId?: string;
  onClose: () => void;
  onSaved: () => void | Promise<void>;
}) {
  const [form, setForm] = useState<ProductForm>(blankForm);
  const [categories, setCategories] = useState<CategoryOption[]>([]);
  const [product, setProduct] = useState<AdminProductDetail | null>(null);
  const [loading, setLoading] = useState(Boolean(productId));
  const [saving, setSaving] = useState(false);
  const [error, setError] = useState("");
  const [variantDraft, setVariantDraft] = useState({
    name: "",
    sku: "",
    price: "",
    compare: "",
  });
  const [stockDraft, setStockDraft] = useState({
    variant_id: "",
    batch_no: "",
    quantity: "",
    expiry_date: "",
    mfg_date: "",
  });
  const [images, setImages] = useState<ProductImageDraft[]>([]);
  const [pendingUploads, setPendingUploads] = useState<PendingUpload[]>([]);
  const [uploadError, setUploadError] = useState("");
  const [savingImages, setSavingImages] = useState(false);
  const [manualUrl, setManualUrl] = useState("");
  const fileInputRef = useRef<HTMLInputElement | null>(null);
  const cloudinaryReady = cloudinaryConfigured();

  useEffect(() => {
    let active = true;

    apiRequest<{ categories: CategoryOption[] }>("/categories")
      .then((response) => {
        if (active) {
          setCategories(response.categories ?? []);
          setForm((current) =>
            current.category_id
              ? current
              : { ...current, category_id: response.categories?.[0]?.id ?? "" },
          );
        }
      })
      .catch(() => {
        // The category selector falls back to the product's current category.
      });

    return () => {
      active = false;
    };
  }, []);

  useEffect(() => {
    if (!productId) {
      return;
    }

    let active = true;
    authorizedRequest<{ product: AdminProductDetail }>(`/admin/products/${productId}`)
      .then((response) => {
        if (!active) {
          return;
        }
        setProduct(response.product);
        setForm(toForm(response.product));
        setImages(toImages(response.product));
        setStockDraft((current) => ({
          ...current,
          variant_id: response.product.variants[0]?.id ?? "",
        }));
      })
      .catch((caught) => {
        if (active) {
          setError(caught instanceof ApiError ? caught.message : "Could not load the product.");
        }
      })
      .finally(() => {
        if (active) {
          setLoading(false);
        }
      });

    return () => {
      active = false;
    };
  }, [productId]);

  function update<K extends keyof ProductForm>(key: K, value: ProductForm[K]) {
    setForm((current) => ({ ...current, [key]: value }));
    if (error) {
      setError("");
    }
  }

  async function persistImages(next: ProductImageDraft[]) {
    if (!productId) {
      return;
    }

    setSavingImages(true);

    try {
      const response = await authorizedRequest<{ product: AdminProductDetail }>(
        `/admin/products/${productId}/images`,
        { method: "PUT", body: { images: imagePayload(next) } },
      );
      setProduct(response.product);
      setImages(toImages(response.product));
      setUploadError("");
    } catch (caught) {
      setUploadError(
        caught instanceof ApiError
          ? caught.message
          : "Could not save the product images.",
      );
    } finally {
      setSavingImages(false);
    }
  }

  async function handleFiles(fileList: FileList | File[] | null) {
    if (!fileList || pendingUploads.length > 0) {
      return;
    }

    const files = Array.from(fileList);

    if (files.length === 0) {
      return;
    }

    const available = 7 - images.length;

    if (available <= 0) {
      setUploadError("You can add up to 7 images.");
      return;
    }

    const accepted = files.slice(0, available);

    if (files.length > available) {
      setUploadError(`Only ${available} more image(s) can be added.`);
    } else {
      setUploadError("");
    }

    const pending = accepted.map((file, index) => ({
      id: `${Date.now()}-${index}-${file.name}`,
      name: file.name,
    }));
    setPendingUploads((current) => [...current, ...pending]);

    const uploaded: ProductImageDraft[] = [];
    const failed: string[] = [];

    for (let index = 0; index < accepted.length; index += 1) {
      try {
        const result = await uploadProductImage(accepted[index]);
        uploaded.push({
          url: result.secure_url,
          public_id: result.public_id,
          alt_text: form.name_en.trim() || product?.name.en || "Product image",
          is_primary: false,
        });
      } catch (caught) {
        failed.push(
          caught instanceof Error ? caught.message : accepted[index].name,
        );
      } finally {
        setPendingUploads((current) =>
          current.filter((item) => item.id !== pending[index].id),
        );
      }
    }

    if (uploaded.length > 0) {
      const next = normalizeImages([...images, ...uploaded]);
      setImages(next);
      await persistImages(next);
    }

    if (failed.length > 0) {
      setUploadError(failed.join(" "));
    }
  }

  async function handleRemoveImage(index: number) {
    const next = normalizeImages(
      images.filter((_, itemIndex) => itemIndex !== index),
    );
    setImages(next);
    await persistImages(next);
  }

  async function handlePrimaryImage(index: number) {
    const next = images.map((image, itemIndex) => ({
      ...image,
      is_primary: itemIndex === index,
    }));
    setImages(next);
    await persistImages(next);
  }

  async function handleMoveImage(index: number, direction: -1 | 1) {
    const target = index + direction;

    if (target < 0 || target >= images.length) {
      return;
    }

    const next = [...images];
    [next[index], next[target]] = [next[target], next[index]];
    setImages(next);
    await persistImages(next);
  }

  async function handleAddManualUrl() {
    const url = manualUrl.trim();

    if (!url || (!url.startsWith("https://") && !url.startsWith("http://"))) {
      setUploadError("Image URL must start with https:// or http://.");
      return;
    }

    if (images.length >= 7) {
      setUploadError("You can add up to 7 images.");
      return;
    }

    const next = normalizeImages([
      ...images,
      {
        url,
        public_id: "",
        alt_text: form.name_en.trim() || product?.name.en || "Product image",
        is_primary: false,
      },
    ]);
    setManualUrl("");
    setImages(next);
    await persistImages(next);
  }

  function buildBody() {
    const price = bdt(form.price, true);
    const compare = form.compare_at_price.trim() ? bdt(form.compare_at_price) : null;
    const cost = form.cost_price.trim() ? bdt(form.cost_price) : null;

    if (compare !== null && compare < price) {
      throw new Error("Compare-at price must be at least the selling price.");
    }

    return {
      category_id: form.category_id || categories[0]?.id || "",
      name_bn: form.name_bn.trim(),
      name_en: form.name_en.trim(),
      slug: form.slug.trim(),
      sku_base: form.sku_base.trim(),
      short_description_bn: form.short_description_bn.trim(),
      short_description_en: form.short_description_en.trim(),
      description_bn: form.description_bn.trim(),
      description_en: form.description_en.trim(),
      size_bn: form.size_bn.trim(),
      size_en: form.size_en.trim(),
      pack_label: form.pack_label.trim(),
      price,
      compare_at_price: compare,
      cost_price: cost,
      status: form.status,
      is_featured: form.is_featured,
      badge: form.badge.trim(),
      tone: form.tone.trim(),
      kind: form.kind.trim(),
      seo_title: form.seo_title.trim(),
      seo_description: form.seo_description.trim(),
      highlights: {
        bn: lines(form.highlights_bn),
        en: lines(form.highlights_en),
      },
    };
  }

  async function saveProduct() {
    setSaving(true);
    setError("");

    try {
      const body = buildBody();

      if (productId) {
        const response = await authorizedRequest<{ product: AdminProductDetail }>(
          `/admin/products/${productId}`,
          { method: "PUT", body },
        );
        setProduct(response.product);
        setForm(toForm(response.product));
      } else {
        if (!form.variant_sku.trim()) {
          throw new Error("A variant SKU is required.");
        }

        const created = await authorizedRequest<{ product: AdminProductDetail }>(
          "/admin/products",
          {
            method: "POST",
            body: {
              ...body,
              variant_name: form.variant_name.trim() || "Default",
              variant_sku: form.variant_sku.trim(),
              stock_quantity: Number(form.stock_quantity || "0"),
              batch_no: form.batch_no.trim(),
              expiry_date: form.expiry_date || undefined,
            },
          },
        );

        if (images.length > 0 && created.product?.id) {
          await authorizedRequest(`/admin/products/${created.product.id}/images`, {
            method: "PUT",
            body: { images: imagePayload(normalizeImages(images)) },
          });
        }

        await onSaved();
        onClose();
        return;
      }

      await onSaved();
    } catch (caught) {
      setError(
        caught instanceof ApiError
          ? caught.message
          : caught instanceof Error
            ? caught.message
            : "Could not save the product.",
      );
    } finally {
      setSaving(false);
    }
  }

  async function saveVariant(variant: AdminProductVariant) {
    setError("");

    try {
      await authorizedRequest(`/admin/variants/${variant.id}`, {
        method: "PATCH",
        body: {
          name: variant.name,
          sku: variant.sku,
          price: variant.price,
          is_active: variant.is_active,
        },
      });
      const response = await authorizedRequest<{ product: AdminProductDetail }>(
        `/admin/products/${productId}`,
      );
      setProduct(response.product);
      setForm(toForm(response.product));
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : "Could not save the variant.");
    }
  }

  async function addVariant() {
    if (!productId) {
      return;
    }

    setError("");

    try {
      const price = bdt(variantDraft.price, true);
      await authorizedRequest(`/admin/products/${productId}/variants`, {
        method: "POST",
        body: {
          name: variantDraft.name,
          sku: variantDraft.sku,
          price,
          compare_at_price: variantDraft.compare.trim()
            ? bdt(variantDraft.compare)
            : null,
          is_active: true,
        },
      });
      setVariantDraft({ name: "", sku: "", price: "", compare: "" });
      const response = await authorizedRequest<{ product: AdminProductDetail }>(
        `/admin/products/${productId}`,
      );
      setProduct(response.product);
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : "Could not add the variant.");
    }
  }

  async function deactivateVariant(variant: AdminProductVariant) {
    if (!window.confirm(`Deactivate variant ${variant.sku}?`)) {
      return;
    }

    try {
      await authorizedRequest(`/admin/variants/${variant.id}`, { method: "DELETE" });
      const response = await authorizedRequest<{ product: AdminProductDetail }>(
        `/admin/products/${productId}`,
      );
      setProduct(response.product);
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : "Could not deactivate the variant.");
    }
  }

  async function receiveStock() {
    setError("");

    try {
      await authorizedRequest("/admin/inventory", {
        method: "POST",
        body: {
          variant_id: stockDraft.variant_id,
          batch_no: stockDraft.batch_no,
          quantity: Number(stockDraft.quantity),
          expiry_date: stockDraft.expiry_date || undefined,
          mfg_date: stockDraft.mfg_date || undefined,
        },
      });
      setStockDraft({
        variant_id: product?.variants[0]?.id ?? "",
        batch_no: "",
        quantity: "",
        expiry_date: "",
        mfg_date: "",
      });
      const response = await authorizedRequest<{ product: AdminProductDetail }>(
        `/admin/products/${productId}`,
      );
      setProduct(response.product);
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : "Could not receive stock.");
    }
  }

  async function adjustBatch(batchId: string) {
    const raw = window.prompt("Quantity adjustment (for example 10 or -5):");

    if (!raw) {
      return;
    }

    try {
      await authorizedRequest("/admin/inventory/adjust", {
        method: "POST",
        body: {
          batch_id: batchId,
          quantity_delta: Number(raw),
          reason: "Admin product editor adjustment",
        },
      });
      const response = await authorizedRequest<{ product: AdminProductDetail }>(
        `/admin/products/${productId}`,
      );
      setProduct(response.product);
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : "Could not adjust stock.");
    }
  }

  async function deleteProduct() {
    if (!productId || !window.confirm("Archive this product? It will be hidden from the store.")) {
      return;
    }

    try {
      await authorizedRequest(`/admin/products/${productId}`, { method: "DELETE" });
      await onSaved();
      onClose();
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : "Could not archive the product.");
    }
  }

  return (
    <div className="fixed inset-0 z-[70] flex items-end justify-center bg-forest-deep/55 p-0 backdrop-blur-sm sm:items-center sm:p-6">
      <div className="max-h-[94dvh] w-full max-w-4xl overflow-y-auto rounded-t-[2rem] bg-background shadow-2xl sm:rounded-[2rem]">
        <div className="sticky top-0 z-10 flex items-center justify-between gap-3 border-b border-border/70 bg-background/95 px-5 py-4 backdrop-blur">
          <div>
            <p className="text-[9.5px] font-bold uppercase tracking-[0.18em] text-clay">
              {productId ? "Edit product" : "New product"}
            </p>
            <h2 className="font-display text-xl font-semibold text-forest-deep">
              {form.name_en || form.name_bn || "Product editor"}
            </h2>
          </div>
          <button
            type="button"
            onClick={onClose}
            className="flex size-8 items-center justify-center rounded-full border border-border/70 text-muted-foreground hover:text-forest"
            aria-label="Close product editor"
          >
            <X className="size-4" />
          </button>
        </div>

        {loading ? (
          <div className="flex items-center justify-center p-12 text-[11px] text-muted-foreground">
            <Loader2 className="mr-2 size-4 animate-spin text-forest" />
            Loading product...
          </div>
        ) : (
          <div className="space-y-4 p-5">
            {error ? (
              <p className="rounded-xl bg-clay/5 px-3 py-2 text-[11px] font-medium text-clay">
                {error}
              </p>
            ) : null}

            <section className="rounded-2xl border border-border/70 bg-card p-4">
              <h3 className="text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                Product details
              </h3>
              <div className="mt-3 grid gap-2.5 sm:grid-cols-2">
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Name (English)
                  </span>
                  <input
                    value={form.name_en}
                    onChange={(event) => update("name_en", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Name (Bangla)
                  </span>
                  <input
                    value={form.name_bn}
                    onChange={(event) => update("name_bn", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Slug
                  </span>
                  <input
                    value={form.slug}
                    onChange={(event) => update("slug", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Category
                  </span>
                  <select
                    value={form.category_id}
                    onChange={(event) => update("category_id", event.target.value)}
                    className={inputClass}
                  >
                    {categories.map((category) => (
                      <option key={category.id} value={category.id}>
                        {category.name.en} / {category.name.bn}
                      </option>
                    ))}
                    {product && !categories.some((item) => item.id === product.category_id) ? (
                      <option value={product.category_id}>{product.category_name}</option>
                    ) : null}
                  </select>
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Selling price (INR)
                  </span>
                  <input
                    value={form.price}
                    onChange={(event) => update("price", event.target.value)}
                    inputMode="decimal"
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Compare at (INR)
                  </span>
                  <input
                    value={form.compare_at_price}
                    onChange={(event) => update("compare_at_price", event.target.value)}
                    inputMode="decimal"
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Status
                  </span>
                  <select
                    value={form.status}
                    onChange={(event) =>
                      update("status", event.target.value as ProductForm["status"])
                    }
                    className={inputClass}
                  >
                    <option value="active">active</option>
                    <option value="draft">draft</option>
                    <option value="archived">archived</option>
                  </select>
                </label>
                <label className="flex h-9 items-center gap-2 self-end text-[10.5px] text-forest-deep">
                  <input
                    type="checkbox"
                    checked={form.is_featured}
                    onChange={(event) => update("is_featured", event.target.checked)}
                    className="size-3.5 accent-forest"
                  />
                  Featured on storefront
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Short description (English)
                  </span>
                  <input
                    value={form.short_description_en}
                    onChange={(event) => update("short_description_en", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Short description (Bangla)
                  </span>
                  <input
                    value={form.short_description_bn}
                    onChange={(event) => update("short_description_bn", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Size (English)
                  </span>
                  <input
                    value={form.size_en}
                    onChange={(event) => update("size_en", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Size (Bangla)
                  </span>
                  <input
                    value={form.size_bn}
                    onChange={(event) => update("size_bn", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Pack label
                  </span>
                  <input
                    value={form.pack_label}
                    onChange={(event) => update("pack_label", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Badge
                  </span>
                  <select
                    value={form.badge}
                    onChange={(event) => update("badge", event.target.value)}
                    className={inputClass}
                  >
                    <option value="">None</option>
                    <option value="bestseller">bestseller</option>
                    <option value="new">new</option>
                  </select>
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Description (English)
                  </span>
                  <textarea
                    value={form.description_en}
                    onChange={(event) => update("description_en", event.target.value)}
                    className={cn(textareaClass, "h-24")}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Description (Bangla)
                  </span>
                  <textarea
                    value={form.description_bn}
                    onChange={(event) => update("description_bn", event.target.value)}
                    className={cn(textareaClass, "h-24")}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Highlights (English, one per line)
                  </span>
                  <textarea
                    value={form.highlights_en}
                    onChange={(event) => update("highlights_en", event.target.value)}
                    className={cn(textareaClass, "h-24")}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Highlights (Bangla, one per line)
                  </span>
                  <textarea
                    value={form.highlights_bn}
                    onChange={(event) => update("highlights_bn", event.target.value)}
                    className={cn(textareaClass, "h-24")}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    SEO title
                  </span>
                  <input
                    value={form.seo_title}
                    onChange={(event) => update("seo_title", event.target.value)}
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    SEO description
                  </span>
                  <input
                    value={form.seo_description}
                    onChange={(event) => update("seo_description", event.target.value)}
                    className={inputClass}
                  />
                </label>
              </div>

              {!productId ? (
                <div className="mt-3 grid gap-2.5 rounded-xl bg-sand/40 p-3 sm:grid-cols-3">
                  <label className="block">
                    <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                      Default variant
                    </span>
                    <input
                      value={form.variant_name}
                      onChange={(event) => update("variant_name", event.target.value)}
                      className={inputClass}
                    />
                  </label>
                  <label className="block">
                    <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                      SKU
                    </span>
                    <input
                      value={form.variant_sku}
                      onChange={(event) => update("variant_sku", event.target.value)}
                      className={inputClass}
                    />
                  </label>
                  <label className="block">
                    <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                      Initial stock
                    </span>
                    <input
                      value={form.stock_quantity}
                      onChange={(event) => update("stock_quantity", event.target.value)}
                      inputMode="numeric"
                      className={inputClass}
                    />
                  </label>
                  <label className="block">
                    <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                      Batch number
                    </span>
                    <input
                      value={form.batch_no}
                      onChange={(event) => update("batch_no", event.target.value)}
                      placeholder="Optional"
                      className={inputClass}
                    />
                  </label>
                  <label className="block">
                    <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                      Expiry date
                    </span>
                    <input
                      value={form.expiry_date}
                      onChange={(event) => update("expiry_date", event.target.value)}
                      placeholder="YYYY-MM-DD"
                      className={inputClass}
                    />
                  </label>
                </div>
              ) : null}

              <div className="mt-3 flex flex-wrap gap-2">
                <button
                  type="button"
                  onClick={() => void saveProduct()}
                  disabled={saving}
                  className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-60"
                >
                  {saving ? <Loader2 className="size-3.5 animate-spin" /> : null}
                  {productId ? "Save product" : "Create product"}
                </button>
                {productId ? (
                  <button
                    type="button"
                    onClick={() => void deleteProduct()}
                    className="inline-flex h-9 items-center gap-1.5 rounded-full bg-clay/10 px-4 text-[10.5px] font-semibold text-clay"
                  >
                    <Trash2 className="size-3.5" />
                    Archive product
                  </button>
                ) : null}
              </div>
            </section>

            <section className="rounded-2xl border border-border/70 bg-card p-4">
              <div className="flex flex-wrap items-start justify-between gap-3">
                <div>
                  <h3 className="text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    Product images
                  </h3>
                  <p className="mt-1 text-[9.5px] leading-4 text-muted-foreground">
                    Upload up to 7 photos. The starred image is used on cards and the product page.
                  </p>
                </div>
                <span className="rounded-full bg-forest/8 px-2.5 py-1 text-[9px] font-bold text-forest">
                  {images.length}/7
                </span>
              </div>

              {uploadError ? (
                <p className="mt-2 rounded-xl bg-clay/5 px-3 py-2 text-[10.5px] font-medium text-clay">
                  {uploadError}
                </p>
              ) : null}

              {!cloudinaryReady ? (
                <p className="mt-2 rounded-xl bg-gold/10 px-3 py-2 text-[10px] leading-4 text-forest-deep">
                  Cloudinary upload is not configured. Add NEXT_PUBLIC_CLOUDINARY_CLOUD_NAME and
                  NEXT_PUBLIC_CLOUDINARY_UPLOAD_PRESET, or paste an image URL below.
                </p>
              ) : null}

              <div
                className="mt-3"
                onDragOver={(event) => event.preventDefault()}
                onDrop={(event) => {
                  event.preventDefault();
                  void handleFiles(event.dataTransfer.files);
                }}
              >
                <div className="grid grid-cols-3 gap-2 sm:grid-cols-4">
                  {images.map((image, index) => (
                    <div
                      key={image.id ?? `${image.url}-${index}`}
                      className="group relative aspect-square overflow-hidden rounded-xl border border-border/70 bg-sand/30"
                    >
                      <img
                        src={image.url}
                        alt={image.alt_text || "Product image"}
                        className="h-full w-full object-cover"
                      />
                      <div className="absolute inset-x-0 top-0 flex items-center justify-between gap-1 bg-gradient-to-b from-forest-deep/65 to-transparent p-1.5">
                        <button
                          type="button"
                          onClick={() => void handlePrimaryImage(index)}
                          aria-label="Make primary image"
                          className={cn(
                            "flex size-6 items-center justify-center rounded-full backdrop-blur transition-colors",
                            image.is_primary
                              ? "bg-gold text-forest-deep"
                              : "bg-cream/80 text-forest-deep hover:bg-gold/80",
                          )}
                        >
                          <Star
                            className="size-3"
                            fill={image.is_primary ? "currentColor" : "none"}
                          />
                        </button>
                        <button
                          type="button"
                          onClick={() => void handleRemoveImage(index)}
                          aria-label="Remove image"
                          className="flex size-6 items-center justify-center rounded-full bg-cream/80 text-clay backdrop-blur transition-colors hover:bg-clay hover:text-cream"
                        >
                          <X className="size-3" />
                        </button>
                      </div>
                      <div className="absolute inset-x-0 bottom-0 flex items-center justify-between bg-forest-deep/70 px-1 py-1 text-cream backdrop-blur">
                        <button
                          type="button"
                          onClick={() => void handleMoveImage(index, -1)}
                          disabled={index === 0}
                          aria-label="Move image earlier"
                          className="flex size-6 items-center justify-center rounded-full disabled:opacity-30"
                        >
                          <ArrowLeft className="size-3" />
                        </button>
                        <span className="text-[8px] font-bold uppercase tracking-[0.08em]">
                          {image.is_primary ? "Primary" : index + 1}
                        </span>
                        <button
                          type="button"
                          onClick={() => void handleMoveImage(index, 1)}
                          disabled={index === images.length - 1}
                          aria-label="Move image later"
                          className="flex size-6 items-center justify-center rounded-full disabled:opacity-30"
                        >
                          <ArrowRight className="size-3" />
                        </button>
                      </div>
                    </div>
                  ))}

                  {pendingUploads.map((item) => (
                    <div
                      key={item.id}
                      className="flex aspect-square flex-col items-center justify-center rounded-xl border border-dashed border-forest/25 bg-forest/5 px-2 text-center"
                    >
                      <Loader2 className="size-4 animate-spin text-forest" />
                      <span className="mt-1.5 line-clamp-2 text-[8px] font-medium text-muted-foreground">
                        {item.name}
                      </span>
                    </div>
                  ))}

                  {images.length + pendingUploads.length < 7 ? (
                    <button
                      type="button"
                      onClick={() => fileInputRef.current?.click()}
                      disabled={pendingUploads.length > 0 || savingImages}
                      className="flex aspect-square flex-col items-center justify-center gap-1 rounded-xl border border-dashed border-forest/30 bg-forest/5 px-2 text-center text-forest transition-colors hover:border-forest/60 hover:bg-forest/10 disabled:cursor-not-allowed disabled:opacity-50"
                    >
                      <ImagePlus className="size-4" />
                      <span className="text-[8.5px] font-semibold leading-3">
                        Add images
                      </span>
                    </button>
                  ) : null}
                </div>

                <input
                  ref={fileInputRef}
                  type="file"
                  accept="image/*"
                  multiple
                  className="hidden"
                  onChange={(event) => {
                    void handleFiles(event.target.files);
                    event.target.value = "";
                  }}
                />
              </div>

              <div className="mt-3 flex flex-col gap-2 sm:flex-row">
                <input
                  value={manualUrl}
                  onChange={(event) => setManualUrl(event.target.value)}
                  placeholder="Or paste an HTTPS image URL"
                  className={inputClass}
                />
                <button
                  type="button"
                  onClick={() => void handleAddManualUrl()}
                  disabled={savingImages}
                  className="h-9 shrink-0 rounded-xl bg-forest px-3 text-[10.5px] font-semibold text-cream transition-colors hover:bg-forest-deep disabled:opacity-50"
                >
                  Add URL
                </button>
              </div>

              <p className="mt-2 text-[9px] leading-4 text-muted-foreground">
                JPG, PNG or WebP · max 8MB each · up to 7 images. Drag and drop is supported.
              </p>
            </section>

            {product ? (
              <>
                <section className="rounded-2xl border border-border/70 bg-card p-4">
                  <h3 className="text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    Variants
                  </h3>
                  <div className="mt-3 space-y-2">
                    {product.variants.map((variant) => (
                      <div
                        key={variant.id}
                        className="grid gap-2 rounded-xl border border-border/60 bg-background p-2.5 sm:grid-cols-[1fr_1fr_1fr_auto_auto] sm:items-end"
                      >
                        <label className="block">
                          <span className="mb-0.5 block text-[8.5px] font-bold uppercase tracking-[0.08em] text-muted-foreground">
                            Name
                          </span>
                          <input
                            value={variant.name}
                            onChange={(event) => {
                              const updated = { ...variant, name: event.target.value };
                              setProduct({
                                ...product,
                                variants: product.variants.map((item) =>
                                  item.id === variant.id ? updated : item,
                                ),
                              });
                            }}
                            className={inputClass}
                          />
                        </label>
                        <label className="block">
                          <span className="mb-0.5 block text-[8.5px] font-bold uppercase tracking-[0.08em] text-muted-foreground">
                            SKU
                          </span>
                          <input
                            value={variant.sku}
                            onChange={(event) => {
                              const updated = { ...variant, sku: event.target.value };
                              setProduct({
                                ...product,
                                variants: product.variants.map((item) =>
                                  item.id === variant.id ? updated : item,
                                ),
                              });
                            }}
                            className={inputClass}
                          />
                        </label>
                        <label className="block">
                          <span className="mb-0.5 block text-[8.5px] font-bold uppercase tracking-[0.08em] text-muted-foreground">
                            Price (INR)
                          </span>
                          <input
                            value={String(variant.price / 100)}
                            onChange={(event) => {
                              const updated = {
                                ...variant,
                                price: Math.round(Number(event.target.value || "0") * 100),
                              };
                              setProduct({
                                ...product,
                                variants: product.variants.map((item) =>
                                  item.id === variant.id ? updated : item,
                                ),
                              });
                            }}
                            inputMode="decimal"
                            className={inputClass}
                          />
                        </label>
                        <label className="flex h-9 items-center gap-1 text-[9.5px] text-forest-deep">
                          <input
                            type="checkbox"
                            checked={variant.is_active}
                            onChange={(event) => {
                              const updated = { ...variant, is_active: event.target.checked };
                              setProduct({
                                ...product,
                                variants: product.variants.map((item) =>
                                  item.id === variant.id ? updated : item,
                                ),
                              });
                            }}
                            className="size-3 accent-forest"
                          />
                          Active
                        </label>
                        <div className="flex gap-1">
                          <button
                            type="button"
                            onClick={() => void saveVariant(variant)}
                            className="h-9 rounded-full bg-forest px-3 text-[9.5px] font-semibold text-cream"
                          >
                            Save
                          </button>
                          <button
                            type="button"
                            onClick={() => void deactivateVariant(variant)}
                            className="flex size-9 items-center justify-center rounded-full bg-clay/10 text-clay"
                            aria-label="Deactivate variant"
                          >
                            <Trash2 className="size-3" />
                          </button>
                        </div>
                      </div>
                    ))}
                  </div>

                  <div className="mt-3 grid gap-2 rounded-xl bg-sand/40 p-3 sm:grid-cols-5 sm:items-end">
                    <input
                      placeholder="Variant name"
                      value={variantDraft.name}
                      onChange={(event) =>
                        setVariantDraft({ ...variantDraft, name: event.target.value })
                      }
                      className={inputClass}
                    />
                    <input
                      placeholder="SKU"
                      value={variantDraft.sku}
                      onChange={(event) =>
                        setVariantDraft({ ...variantDraft, sku: event.target.value })
                      }
                      className={inputClass}
                    />
                    <input
                      placeholder="Price INR"
                      value={variantDraft.price}
                      onChange={(event) =>
                        setVariantDraft({ ...variantDraft, price: event.target.value })
                      }
                      inputMode="decimal"
                      className={inputClass}
                    />
                    <input
                      placeholder="Compare INR"
                      value={variantDraft.compare}
                      onChange={(event) =>
                        setVariantDraft({ ...variantDraft, compare: event.target.value })
                      }
                      inputMode="decimal"
                      className={inputClass}
                    />
                    <button
                      type="button"
                      onClick={() => void addVariant()}
                      className="inline-flex h-9 items-center justify-center gap-1 rounded-full bg-forest px-3 text-[9.5px] font-semibold text-cream"
                    >
                      <Plus className="size-3" />
                      Add variant
                    </button>
                  </div>
                </section>

                <section className="rounded-2xl border border-border/70 bg-card p-4">
                  <h3 className="text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    Stock batches
                  </h3>
                  <div className="mt-3 space-y-2">
                    {product.batches.map((batch) => (
                      <div
                        key={batch.id}
                        className="flex flex-wrap items-center justify-between gap-2 rounded-xl border border-border/60 bg-background px-3 py-2 text-[10.5px]"
                      >
                        <span className="font-mono font-semibold text-forest-deep">
                          {batch.batch_no}
                        </span>
                        <span className="text-muted-foreground">
                          {batch.qty_remaining} / {batch.qty_received} left
                        </span>
                        <span className="text-muted-foreground">
                          Expiry {batch.expiry_date ?? "—"}
                        </span>
                        <button
                          type="button"
                          onClick={() => void adjustBatch(batch.id)}
                          className="rounded-full bg-forest/8 px-2.5 py-1 text-[9px] font-semibold text-forest"
                        >
                          Adjust
                        </button>
                      </div>
                    ))}
                    {product.batches.length === 0 ? (
                      <p className="text-[10.5px] text-muted-foreground">No stock batches.</p>
                    ) : null}
                  </div>

                  <div className="mt-3 grid gap-2 rounded-xl bg-sand/40 p-3 sm:grid-cols-5 sm:items-end">
                    <select
                      value={stockDraft.variant_id}
                      onChange={(event) =>
                        setStockDraft({ ...stockDraft, variant_id: event.target.value })
                      }
                      className={inputClass}
                    >
                      {product.variants.map((variant) => (
                        <option key={variant.id} value={variant.id}>
                          {variant.name} · {variant.sku}
                        </option>
                      ))}
                    </select>
                    <input
                      placeholder="Batch no"
                      value={stockDraft.batch_no}
                      onChange={(event) =>
                        setStockDraft({ ...stockDraft, batch_no: event.target.value })
                      }
                      className={inputClass}
                    />
                    <input
                      placeholder="Quantity"
                      value={stockDraft.quantity}
                      onChange={(event) =>
                        setStockDraft({ ...stockDraft, quantity: event.target.value })
                      }
                      inputMode="numeric"
                      className={inputClass}
                    />
                    <input
                      placeholder="Expiry YYYY-MM-DD"
                      value={stockDraft.expiry_date}
                      onChange={(event) =>
                        setStockDraft({ ...stockDraft, expiry_date: event.target.value })
                      }
                      className={inputClass}
                    />
                    <button
                      type="button"
                      onClick={() => void receiveStock()}
                      className="inline-flex h-9 items-center justify-center gap-1 rounded-full bg-forest px-3 text-[9.5px] font-semibold text-cream"
                    >
                      <Plus className="size-3" />
                      Receive
                    </button>
                  </div>
                </section>
              </>
            ) : null}
          </div>
        )}
      </div>
    </div>
  );
}
