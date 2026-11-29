"use client";

import { Loader2, Plus, Trash2 } from "lucide-react";
import { useEffect, useRef, useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminTable,
  useAdminData,
} from "@/components/admin/admin-ui";
import {
  ApiError,
  type AdminBanner,
  type AdminContent,
  type AdminFaq,
  type AdminPage,
  type StorefrontHomeContent,
} from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const inputClass =
  "h-9 w-full rounded-xl border border-border/80 bg-background px-3 text-[11.5px] outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

const textareaClass =
  "w-full rounded-xl border border-border/80 bg-background px-3 py-2 text-[11.5px] leading-5 outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

type ContentTab = "home" | "offers" | "pages" | "faqs";

type BannerDraft = {
  id?: string;
  placement: string;
  title: string;
  subtitle: string;
  link_url: string;
  cta_label: string;
  theme: string;
  body: string;
  sort_order: string;
  starts_at: string;
  ends_at: string;
  is_active: boolean;
};

type PageDraft = {
  id?: string;
  slug: string;
  title: string;
  body_md: string;
  seo_title: string;
  seo_description: string;
  is_published: boolean;
};

type FaqDraft = {
  id?: string;
  category: string;
  question: string;
  answer_md: string;
  sort_order: string;
  is_active: boolean;
};

const emptyBanner: BannerDraft = {
  placement: "home",
  title: "",
  subtitle: "",
  link_url: "/shop",
  cta_label: "Shop now",
  theme: "forest",
  body: "",
  sort_order: "0",
  starts_at: "",
  ends_at: "",
  is_active: true,
};

const emptyPage: PageDraft = {
  slug: "",
  title: "",
  body_md: "",
  seo_title: "",
  seo_description: "",
  is_published: true,
};

const emptyFaq: FaqDraft = {
  category: "General",
  question: "",
  answer_md: "",
  sort_order: "0",
  is_active: true,
};

function getCopy(home: StorefrontHomeContent, path: string[]): string {
  let node: unknown = home;

  for (const key of path) {
    if (node === null || typeof node !== "object") {
      return "";
    }
    node = (node as Record<string, unknown>)[key];
  }

  return typeof node === "string" ? node : "";
}

function CopyField({
  home,
  path,
  label,
  multiline = false,
  onChange,
}: {
  home: StorefrontHomeContent;
  path: string[];
  label: string;
  multiline?: boolean;
  onChange: (path: string[], value: string) => void;
}) {
  const value = getCopy(home, path);

  return (
    <label className="block">
      <span className="mb-1 block text-[9px] font-semibold text-forest-deep">
        {label}
      </span>
      {multiline ? (
        <textarea
          value={value}
          onChange={(event) => onChange(path, event.target.value)}
          placeholder="Leave blank to use the built-in copy"
          className={cn(textareaClass, "h-16")}
        />
      ) : (
        <input
          value={value}
          onChange={(event) => onChange(path, event.target.value)}
          placeholder="Leave blank to use the built-in copy"
          className={inputClass}
        />
      )}
    </label>
  );
}

function fillBanner(banner: AdminBanner | null): BannerDraft {
  if (!banner) {
    return emptyBanner;
  }

  return {
    id: banner.id,
    placement: banner.placement,
    title: banner.title,
    subtitle: banner.subtitle ?? "",
    link_url: banner.link_url ?? "",
    cta_label: banner.cta_label ?? "",
    theme: banner.theme,
    body: banner.body ?? "",
    sort_order: String(banner.sort_order),
    starts_at: banner.starts_at ?? "",
    ends_at: banner.ends_at ?? "",
    is_active: banner.is_active,
  };
}

function fillPage(page: AdminPage | null): PageDraft {
  if (!page) {
    return emptyPage;
  }

  return {
    id: page.id,
    slug: page.slug,
    title: page.title,
    body_md: page.body_md,
    seo_title: page.seo_title ?? "",
    seo_description: page.seo_description ?? "",
    is_published: page.is_published,
  };
}

function fillFaq(faq: AdminFaq | null): FaqDraft {
  if (!faq) {
    return emptyFaq;
  }

  return {
    id: faq.id,
    category: faq.category,
    question: faq.question,
    answer_md: faq.answer_md,
    sort_order: String(faq.sort_order),
    is_active: faq.is_active,
  };
}

export function AdminContentManager() {
  const [tab, setTab] = useState<ContentTab>("home");
  const [home, setHome] = useState<StorefrontHomeContent>({});
  const [homeInitialized, setHomeInitialized] = useState(false);
  const [savingHome, setSavingHome] = useState(false);
  const [actionError, setActionError] = useState("");
  const [notice, setNotice] = useState("");

  const [bannerDraft, setBannerDraft] = useState<BannerDraft | null>(null);
  const [savingBanner, setSavingBanner] = useState(false);
  const [pageDraft, setPageDraft] = useState<PageDraft | null>(null);
  const [savingPage, setSavingPage] = useState(false);
  const [faqDraft, setFaqDraft] = useState<FaqDraft | null>(null);
  const [savingFaq, setSavingFaq] = useState(false);
  const initialized = useRef(false);

  const { data, loading, error, reload } = useAdminData<AdminContent>("/admin/content");

  useEffect(() => {
    if (!data || initialized.current) {
      return;
    }

    initialized.current = true;
    setHome(data.settings["storefront.home"] ?? {});
    setHomeInitialized(true);
  }, [data]);

  function setCopy(path: string[], value: string) {
    setHome((current) => {
      const next = structuredClone(current) as Record<string, unknown>;
      let node = next;

      for (let index = 0; index < path.length - 1; ++index) {
        const key = path[index];
        const child = node[key];

        if (child === null || typeof child !== "object") {
          node[key] = {};
        }

        node = node[key] as Record<string, unknown>;
      }

      node[path[path.length - 1]] = value;
      return next as StorefrontHomeContent;
    });
  }

  async function saveHome() {
    setSavingHome(true);
    setActionError("");
    setNotice("");

    try {
      await authorizedRequest("/admin/content/settings/storefront.home", {
        method: "PUT",
        body: { value: home },
      });
      setNotice("Home copy saved.");
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not save the home copy.",
      );
    } finally {
      setSavingHome(false);
    }
  }

  async function saveBanner() {
    if (!bannerDraft) {
      return;
    }

    setSavingBanner(true);
    setActionError("");

    try {
      const body = {
        placement: bannerDraft.placement,
        title: bannerDraft.title,
        subtitle: bannerDraft.subtitle,
        link_url: bannerDraft.link_url,
        cta_label: bannerDraft.cta_label,
        theme: bannerDraft.theme,
        body: bannerDraft.body,
        sort_order: Number(bannerDraft.sort_order || "0"),
        starts_at: bannerDraft.starts_at || null,
        ends_at: bannerDraft.ends_at || null,
        is_active: bannerDraft.is_active,
      };

      if (bannerDraft.id) {
        await authorizedRequest(`/admin/banners/${bannerDraft.id}`, {
          method: "PATCH",
          body,
        });
      } else {
        await authorizedRequest("/admin/banners", { method: "POST", body });
      }

      setBannerDraft(null);
      setNotice("Offer saved.");
      await reload();
    } catch (caught) {
      setActionError(caught instanceof ApiError ? caught.message : "Could not save the offer.");
    } finally {
      setSavingBanner(false);
    }
  }

  async function deleteBanner(id: string) {
    if (!window.confirm("Delete this offer?")) {
      return;
    }

    try {
      await authorizedRequest(`/admin/banners/${id}`, { method: "DELETE" });
      await reload();
    } catch (caught) {
      setActionError(caught instanceof ApiError ? caught.message : "Could not delete the offer.");
    }
  }

  async function savePage() {
    if (!pageDraft) {
      return;
    }

    setSavingPage(true);
    setActionError("");

    try {
      const body = {
        slug: pageDraft.slug,
        title: pageDraft.title,
        body_md: pageDraft.body_md,
        seo_title: pageDraft.seo_title,
        seo_description: pageDraft.seo_description,
        is_published: pageDraft.is_published,
      };

      if (pageDraft.id) {
        await authorizedRequest(`/admin/pages/${pageDraft.id}`, {
          method: "PATCH",
          body,
        });
      } else {
        await authorizedRequest("/admin/pages", { method: "POST", body });
      }

      setPageDraft(null);
      setNotice("Page saved.");
      await reload();
    } catch (caught) {
      setActionError(caught instanceof ApiError ? caught.message : "Could not save the page.");
    } finally {
      setSavingPage(false);
    }
  }

  async function deletePage(id: string) {
    if (!window.confirm("Delete this page?")) {
      return;
    }

    try {
      await authorizedRequest(`/admin/pages/${id}`, { method: "DELETE" });
      await reload();
    } catch (caught) {
      setActionError(caught instanceof ApiError ? caught.message : "Could not delete the page.");
    }
  }

  async function saveFaq() {
    if (!faqDraft) {
      return;
    }

    setSavingFaq(true);
    setActionError("");

    try {
      const body = {
        category: faqDraft.category,
        question: faqDraft.question,
        answer_md: faqDraft.answer_md,
        sort_order: Number(faqDraft.sort_order || "0"),
        is_active: faqDraft.is_active,
      };

      if (faqDraft.id) {
        await authorizedRequest(`/admin/faqs/${faqDraft.id}`, {
          method: "PATCH",
          body,
        });
      } else {
        await authorizedRequest("/admin/faqs", { method: "POST", body });
      }

      setFaqDraft(null);
      setNotice("FAQ saved.");
      await reload();
    } catch (caught) {
      setActionError(caught instanceof ApiError ? caught.message : "Could not save the FAQ.");
    } finally {
      setSavingFaq(false);
    }
  }

  async function deleteFaq(id: string) {
    if (!window.confirm("Delete this FAQ?")) {
      return;
    }

    try {
      await authorizedRequest(`/admin/faqs/${id}`, { method: "DELETE" });
      await reload();
    } catch (caught) {
      setActionError(caught instanceof ApiError ? caught.message : "Could not delete the FAQ.");
    }
  }

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap gap-1">
        {(
          [
            ["home", "Home copy"],
            ["offers", "Offers"],
            ["pages", "Pages"],
            ["faqs", "FAQs"],
          ] as const
        ).map(([id, label]) => (
          <button
            key={id}
            type="button"
            onClick={() => setTab(id)}
            className={cn(
              "rounded-full px-3.5 py-1.5 text-[10.5px] font-semibold transition-colors",
              tab === id
                ? "bg-forest text-cream"
                : "border border-border/70 bg-card text-forest/65 hover:text-forest",
            )}
          >
            {label}
          </button>
        ))}
      </div>

      {actionError ? <AdminError message={actionError} /> : null}
      {error ? <AdminError message={error} onRetry={reload} /> : null}
      {notice ? (
        <p className="rounded-xl bg-forest/8 px-3 py-2 text-[10.5px] font-medium text-forest">
          {notice}
        </p>
      ) : null}

      {loading && !data ? (
        <AdminLoading label="Loading content..." />
      ) : tab === "home" ? (
        <AdminPanelCard
          title="Storefront home copy"
          description="Edit the hero, bestsellers, story and newsletter headings. Empty fields fall back to the built-in bilingual copy."
        >
          {!homeInitialized ? (
            <AdminLoading label="Loading copy..." />
          ) : (
            <div className="space-y-4">
              <div className="grid gap-2 rounded-xl bg-sand/35 p-3 sm:grid-cols-2">
                <p className="sm:col-span-2 text-[9px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                  Announcement bar
                </p>
                <CopyField
                  home={home}
                  path={["announcement", "message", "en"]}
                  label="Announcement (English)"
                  multiline
                  onChange={setCopy}
                />
                <CopyField
                  home={home}
                  path={["announcement", "message", "bn"]}
                  label="Announcement (Bangla)"
                  multiline
                  onChange={setCopy}
                />
              </div>

              {(
                [
                  [
                    "hero",
                    "Hero",
                    [
                      ["eyebrow", "Eyebrow"],
                      ["titleLine1", "Title line 1"],
                      ["titleLine2", "Title line 2"],
                      ["description", "Description", true],
                      ["primaryCta", "Primary button"],
                      ["secondaryCta", "Secondary button"],
                    ],
                  ],
                  [
                    "bestsellers",
                    "Bestsellers section",
                    [
                      ["eyebrow", "Eyebrow"],
                      ["title", "Title"],
                      ["subtitle", "Subtitle", true],
                    ],
                  ],
                  [
                    "story",
                    "Story section",
                    [
                      ["eyebrow", "Eyebrow"],
                      ["title", "Title"],
                      ["description", "Description", true],
                      ["cta", "Button"],
                    ],
                  ],
                  [
                    "newsletter",
                    "Newsletter section",
                    [
                      ["eyebrow", "Eyebrow"],
                      ["title", "Title"],
                      ["description", "Description", true],
                    ],
                  ],
                ] as const
              ).map(([section, sectionLabel, fields]) => (
                <div key={section} className="rounded-xl border border-border/60 p-3">
                  <p className="text-[9px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    {sectionLabel}
                  </p>
                  <div className="mt-2 grid gap-2 sm:grid-cols-2">
                    {fields.map(([field, label, multiline]) => (
                      <div key={field} className="contents">
                        <CopyField
                          home={home}
                          path={[section, field, "en"]}
                          label={`${label} (English)`}
                          multiline={Boolean(multiline)}
                          onChange={setCopy}
                        />
                        <CopyField
                          home={home}
                          path={[section, field, "bn"]}
                          label={`${label} (Bangla)`}
                          multiline={Boolean(multiline)}
                          onChange={setCopy}
                        />
                      </div>
                    ))}
                  </div>
                </div>
              ))}

              <button
                type="button"
                onClick={() => void saveHome()}
                disabled={savingHome}
                className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-60"
              >
                {savingHome ? <Loader2 className="size-3.5 animate-spin" /> : null}
                Save home copy
              </button>
            </div>
          )}
        </AdminPanelCard>
      ) : tab === "offers" ? (
        <div className="space-y-3">
          <div className="flex flex-wrap items-center justify-between gap-2">
            <p className="text-[11px] text-muted-foreground">
              {data?.banners.length ?? 0} offers / banners
            </p>
            <button
              type="button"
              onClick={() => setBannerDraft({ ...emptyBanner })}
              className="inline-flex h-8 items-center gap-1 rounded-full bg-forest px-3 text-[10px] font-semibold text-cream"
            >
              <Plus className="size-3" />
              New offer
            </button>
          </div>

          {bannerDraft ? (
            <AdminPanelCard
              title={bannerDraft.id ? "Edit offer" : "New offer"}
              description="Place an offer on any page: home, shop, product, category, cart, checkout, account or all."
            >
              <div className="grid gap-2 sm:grid-cols-2">
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Page placement
                  </span>
                  <select
                    value={bannerDraft.placement}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, placement: event.target.value })
                    }
                    className={inputClass}
                  >
                    {["all", "home", "shop", "product", "category", "cart", "checkout", "account"].map(
                      (placement) => (
                        <option key={placement} value={placement}>
                          {placement}
                        </option>
                      ),
                    )}
                  </select>
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Theme
                  </span>
                  <select
                    value={bannerDraft.theme}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, theme: event.target.value })
                    }
                    className={inputClass}
                  >
                    {["forest", "clay", "gold", "sky", "cream"].map((theme) => (
                      <option key={theme} value={theme}>
                        {theme}
                      </option>
                    ))}
                  </select>
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Title
                  </span>
                  <input
                    value={bannerDraft.title}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, title: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Subtitle
                  </span>
                  <input
                    value={bannerDraft.subtitle}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, subtitle: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Link URL
                  </span>
                  <input
                    value={bannerDraft.link_url}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, link_url: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Button label
                  </span>
                  <input
                    value={bannerDraft.cta_label}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, cta_label: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Starts at (optional)
                  </span>
                  <input
                    value={bannerDraft.starts_at}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, starts_at: event.target.value })
                    }
                    placeholder="2026-11-29T09:00:00Z"
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Ends at (optional)
                  </span>
                  <input
                    value={bannerDraft.ends_at}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, ends_at: event.target.value })
                    }
                    placeholder="2026-12-31T23:59:00Z"
                    className={inputClass}
                  />
                </label>
                <label className="block sm:col-span-2">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Extra body copy
                  </span>
                  <textarea
                    value={bannerDraft.body}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, body: event.target.value })
                    }
                    className={cn(textareaClass, "h-16")}
                  />
                </label>
                <label className="flex items-center gap-2 text-[10px] text-forest-deep">
                  <input
                    type="checkbox"
                    checked={bannerDraft.is_active}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, is_active: event.target.checked })
                    }
                    className="size-3.5 accent-forest"
                  />
                  Active
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Sort order
                  </span>
                  <input
                    value={bannerDraft.sort_order}
                    onChange={(event) =>
                      setBannerDraft({ ...bannerDraft, sort_order: event.target.value })
                    }
                    inputMode="numeric"
                    className={inputClass}
                  />
                </label>
              </div>
              <div className="mt-3 flex gap-2">
                <button
                  type="button"
                  onClick={() => void saveBanner()}
                  disabled={savingBanner}
                  className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-60"
                >
                  {savingBanner ? <Loader2 className="size-3.5 animate-spin" /> : null}
                  Save offer
                </button>
                <button
                  type="button"
                  onClick={() => setBannerDraft(null)}
                  className="inline-flex h-9 items-center rounded-full border border-border/70 px-4 text-[10.5px] font-semibold text-muted-foreground"
                >
                  Cancel
                </button>
              </div>
            </AdminPanelCard>
          ) : null}

          <AdminPanelCard title="Offers" description="Active and scheduled promotions.">
            <AdminTable headings={["Placement", "Title", "Window", "Active", "Actions"]}>
              {(data?.banners ?? []).map((banner) => (
                <tr key={banner.id} className="bg-card">
                  <td className="px-3 py-2.5 text-[10.5px] font-semibold uppercase tracking-[0.08em] text-forest">
                    {banner.placement}
                  </td>
                  <td className="px-3 py-2.5 text-[11px] text-forest-deep">
                    <span className="block font-semibold">{banner.title}</span>
                    <span className="block text-[10px] text-muted-foreground">
                      {banner.subtitle ?? ""}
                    </span>
                  </td>
                  <td className="px-3 py-2.5 text-[9.5px] text-muted-foreground">
                    {banner.starts_at ? new Date(banner.starts_at).toLocaleDateString("en-GB") : "Now"}
                    {" → "}
                    {banner.ends_at ? new Date(banner.ends_at).toLocaleDateString("en-GB") : "No end"}
                  </td>
                  <td className="px-3 py-2.5">
                    <span
                      className={cn(
                        "rounded-full px-2 py-0.5 text-[9px] font-bold uppercase",
                        banner.is_active
                          ? "bg-forest/8 text-forest"
                          : "bg-muted text-muted-foreground",
                      )}
                    >
                      {banner.is_active ? "active" : "inactive"}
                    </span>
                  </td>
                  <td className="px-3 py-2.5">
                    <div className="flex gap-1">
                      <button
                        type="button"
                        onClick={() => setBannerDraft(fillBanner(banner))}
                        className="rounded-full bg-forest/8 px-2 py-1 text-[9px] font-semibold text-forest"
                      >
                        Edit
                      </button>
                      <button
                        type="button"
                        onClick={() => void deleteBanner(banner.id)}
                        className="flex size-7 items-center justify-center rounded-full bg-clay/10 text-clay"
                        aria-label="Delete offer"
                      >
                        <Trash2 className="size-3" />
                      </button>
                    </div>
                  </td>
                </tr>
              ))}
            </AdminTable>
          </AdminPanelCard>
        </div>
      ) : tab === "pages" ? (
        <div className="space-y-3">
          <div className="flex flex-wrap items-center justify-between gap-2">
            <p className="text-[11px] text-muted-foreground">
              {data?.pages.length ?? 0} content pages
            </p>
            <button
              type="button"
              onClick={() => setPageDraft({ ...emptyPage })}
              className="inline-flex h-8 items-center gap-1 rounded-full bg-forest px-3 text-[10px] font-semibold text-cream"
            >
              <Plus className="size-3" />
              New page
            </button>
          </div>

          {pageDraft ? (
            <AdminPanelCard title={pageDraft.id ? "Edit page" : "New page"}>
              <div className="grid gap-2 sm:grid-cols-2">
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Slug
                  </span>
                  <input
                    value={pageDraft.slug}
                    onChange={(event) =>
                      setPageDraft({ ...pageDraft, slug: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Title
                  </span>
                  <input
                    value={pageDraft.title}
                    onChange={(event) =>
                      setPageDraft({ ...pageDraft, title: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block sm:col-span-2">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Body (Markdown)
                  </span>
                  <textarea
                    value={pageDraft.body_md}
                    onChange={(event) =>
                      setPageDraft({ ...pageDraft, body_md: event.target.value })
                    }
                    className={cn(textareaClass, "h-40 font-mono")}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    SEO title
                  </span>
                  <input
                    value={pageDraft.seo_title}
                    onChange={(event) =>
                      setPageDraft({ ...pageDraft, seo_title: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    SEO description
                  </span>
                  <input
                    value={pageDraft.seo_description}
                    onChange={(event) =>
                      setPageDraft({ ...pageDraft, seo_description: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="flex items-center gap-2 text-[10px] text-forest-deep">
                  <input
                    type="checkbox"
                    checked={pageDraft.is_published}
                    onChange={(event) =>
                      setPageDraft({ ...pageDraft, is_published: event.target.checked })
                    }
                    className="size-3.5 accent-forest"
                  />
                  Published
                </label>
              </div>
              <div className="mt-3 flex gap-2">
                <button
                  type="button"
                  onClick={() => void savePage()}
                  disabled={savingPage}
                  className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-60"
                >
                  {savingPage ? <Loader2 className="size-3.5 animate-spin" /> : null}
                  Save page
                </button>
                <button
                  type="button"
                  onClick={() => setPageDraft(null)}
                  className="inline-flex h-9 items-center rounded-full border border-border/70 px-4 text-[10.5px] font-semibold text-muted-foreground"
                >
                  Cancel
                </button>
              </div>
            </AdminPanelCard>
          ) : null}

          <AdminPanelCard title="Pages" description="Published and draft content pages.">
            <AdminTable headings={["Slug", "Title", "State", "Updated", "Actions"]}>
              {(data?.pages ?? []).map((page) => (
                <tr key={page.id} className="bg-card">
                  <td className="px-3 py-2.5 font-mono text-[10.5px] text-forest-deep">
                    {page.slug}
                  </td>
                  <td className="px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                    {page.title}
                  </td>
                  <td className="px-3 py-2.5">
                    <span
                      className={cn(
                        "rounded-full px-2 py-0.5 text-[9px] font-bold uppercase",
                        page.is_published
                          ? "bg-forest/8 text-forest"
                          : "bg-muted text-muted-foreground",
                      )}
                    >
                      {page.is_published ? "published" : "draft"}
                    </span>
                  </td>
                  <td className="px-3 py-2.5 text-[9.5px] text-muted-foreground">
                    {new Date(page.updated_at).toLocaleDateString("en-GB")}
                  </td>
                  <td className="px-3 py-2.5">
                    <div className="flex gap-1">
                      <button
                        type="button"
                        onClick={() => setPageDraft(fillPage(page))}
                        className="rounded-full bg-forest/8 px-2 py-1 text-[9px] font-semibold text-forest"
                      >
                        Edit
                      </button>
                      <button
                        type="button"
                        onClick={() => void deletePage(page.id)}
                        className="flex size-7 items-center justify-center rounded-full bg-clay/10 text-clay"
                        aria-label="Delete page"
                      >
                        <Trash2 className="size-3" />
                      </button>
                    </div>
                  </td>
                </tr>
              ))}
            </AdminTable>
          </AdminPanelCard>
        </div>
      ) : (
        <div className="space-y-3">
          <div className="flex flex-wrap items-center justify-between gap-2">
            <p className="text-[11px] text-muted-foreground">
              {data?.faqs.length ?? 0} FAQs
            </p>
            <button
              type="button"
              onClick={() => setFaqDraft({ ...emptyFaq })}
              className="inline-flex h-8 items-center gap-1 rounded-full bg-forest px-3 text-[10px] font-semibold text-cream"
            >
              <Plus className="size-3" />
              New FAQ
            </button>
          </div>

          {faqDraft ? (
            <AdminPanelCard title={faqDraft.id ? "Edit FAQ" : "New FAQ"}>
              <div className="grid gap-2 sm:grid-cols-2">
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Category
                  </span>
                  <input
                    value={faqDraft.category}
                    onChange={(event) =>
                      setFaqDraft({ ...faqDraft, category: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Sort order
                  </span>
                  <input
                    value={faqDraft.sort_order}
                    onChange={(event) =>
                      setFaqDraft({ ...faqDraft, sort_order: event.target.value })
                    }
                    inputMode="numeric"
                    className={inputClass}
                  />
                </label>
                <label className="block sm:col-span-2">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Question
                  </span>
                  <input
                    value={faqDraft.question}
                    onChange={(event) =>
                      setFaqDraft({ ...faqDraft, question: event.target.value })
                    }
                    className={inputClass}
                  />
                </label>
                <label className="block sm:col-span-2">
                  <span className="mb-1 block text-[9.5px] font-semibold text-forest-deep">
                    Answer (Markdown)
                  </span>
                  <textarea
                    value={faqDraft.answer_md}
                    onChange={(event) =>
                      setFaqDraft({ ...faqDraft, answer_md: event.target.value })
                    }
                    className={cn(textareaClass, "h-24")}
                  />
                </label>
                <label className="flex items-center gap-2 text-[10px] text-forest-deep">
                  <input
                    type="checkbox"
                    checked={faqDraft.is_active}
                    onChange={(event) =>
                      setFaqDraft({ ...faqDraft, is_active: event.target.checked })
                    }
                    className="size-3.5 accent-forest"
                  />
                  Active
                </label>
              </div>
              <div className="mt-3 flex gap-2">
                <button
                  type="button"
                  onClick={() => void saveFaq()}
                  disabled={savingFaq}
                  className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-60"
                >
                  {savingFaq ? <Loader2 className="size-3.5 animate-spin" /> : null}
                  Save FAQ
                </button>
                <button
                  type="button"
                  onClick={() => setFaqDraft(null)}
                  className="inline-flex h-9 items-center rounded-full border border-border/70 px-4 text-[10.5px] font-semibold text-muted-foreground"
                >
                  Cancel
                </button>
              </div>
            </AdminPanelCard>
          ) : null}

          <AdminPanelCard title="FAQs" description="Questions shown on the FAQ page.">
            <AdminTable headings={["Category", "Question", "Active", "Actions"]}>
              {(data?.faqs ?? []).map((faq) => (
                <tr key={faq.id} className="bg-card">
                  <td className="px-3 py-2.5 text-[10.5px] text-muted-foreground">
                    {faq.category}
                  </td>
                  <td className="px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                    {faq.question}
                  </td>
                  <td className="px-3 py-2.5">
                    <span
                      className={cn(
                        "rounded-full px-2 py-0.5 text-[9px] font-bold uppercase",
                        faq.is_active
                          ? "bg-forest/8 text-forest"
                          : "bg-muted text-muted-foreground",
                      )}
                    >
                      {faq.is_active ? "active" : "inactive"}
                    </span>
                  </td>
                  <td className="px-3 py-2.5">
                    <div className="flex gap-1">
                      <button
                        type="button"
                        onClick={() => setFaqDraft(fillFaq(faq))}
                        className="rounded-full bg-forest/8 px-2 py-1 text-[9px] font-semibold text-forest"
                      >
                        Edit
                      </button>
                      <button
                        type="button"
                        onClick={() => void deleteFaq(faq.id)}
                        className="flex size-7 items-center justify-center rounded-full bg-clay/10 text-clay"
                        aria-label="Delete FAQ"
                      >
                        <Trash2 className="size-3" />
                      </button>
                    </div>
                  </td>
                </tr>
              ))}
            </AdminTable>
          </AdminPanelCard>
        </div>
      )}
    </div>
  );
}
