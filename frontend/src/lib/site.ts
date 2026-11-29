import type { SiteContentResponse } from "@/lib/api";

import { cacheLife } from "next/cache";

const FALLBACK: SiteContentResponse = {
  home: {},
  banners: [],
};

function apiBase() {
  const configured =
    process.env.API_INTERNAL_URL ??
    process.env.NEXT_PUBLIC_API_BASE_URL ??
    "";

  if (!configured || configured.startsWith("/")) {
    return null;
  }

  return configured.replace(/\/$/, "");
}

/**
 * Server-side storefront content. The API is the source of truth, but every
 * page remains renderable when the API is temporarily unavailable (for build
 * and local frontend-only work).
 */
export async function getSiteContent(): Promise<SiteContentResponse> {
  "use cache";
  cacheLife("minutes");

  const base = apiBase();

  if (!base) {
    return FALLBACK;
  }

  try {
    const response = await fetch(`${base}/content/site`, {
      next: { revalidate: 60 },
    });

    if (!response.ok) {
      return FALLBACK;
    }

    const payload = (await response.json()) as Partial<SiteContentResponse>;

    return {
      home:
        payload.home && typeof payload.home === "object" ? payload.home : {},
      banners: Array.isArray(payload.banners) ? payload.banners : [],
    };
  } catch {
    return FALLBACK;
  }
}

export async function getContentPage(slug: string) {
  "use cache";
  cacheLife("minutes");

  const base = apiBase();

  if (!base) {
    return null;
  }

  try {
    const response = await fetch(`${base}/content/pages/${encodeURIComponent(slug)}`, {
      next: { revalidate: 60 },
    });

    if (!response.ok) {
      return null;
    }

    const payload = (await response.json()) as {
      page?: {
        slug: string;
        title: string;
        body_md: string;
        seo_title: string | null;
        seo_description: string | null;
        published_at: string | null;
      };
    };

    return payload.page ?? null;
  } catch {
    return null;
  }
}
