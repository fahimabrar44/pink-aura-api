"use client";

import { Check, Loader2, Star, Trash2, X } from "lucide-react";
import { useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  StatusBadge,
  useAdminData,
} from "@/components/admin/admin-ui";
import type { AdminReview, PaginatedResponse } from "@/lib/api";
import { ApiError } from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const statuses = ["pending", "approved", "rejected", "all"] as const;

export function AdminReviews() {
  const [status, setStatus] = useState<(typeof statuses)[number]>("pending");
  const [productQuery, setProductQuery] = useState("");
  const [productFilter, setProductFilter] = useState("");
  const [replies, setReplies] = useState<Record<string, string>>({});
  const [busyId, setBusyId] = useState("");
  const [actionError, setActionError] = useState("");

  const params = new URLSearchParams({ status, limit: "50" });

  if (productFilter) {
    params.set("product", productFilter);
  }

  const { data, loading, error, reload } = useAdminData<
    PaginatedResponse<"reviews", AdminReview>
  >(`/admin/reviews?${params.toString()}`);

  const reviews = data?.reviews ?? [];

  async function moderate(review: AdminReview, next: "approved" | "rejected") {
    setBusyId(review.id);
    setActionError("");

    const reply = replies[review.id]?.trim();

    try {
      await authorizedRequest(`/admin/reviews/${review.id}`, {
        method: "PATCH",
        body: {
          status: next,
          ...(reply ? { admin_reply: reply } : {}),
        },
      });
      setReplies((current) => {
        const copy = { ...current };
        delete copy[review.id];
        return copy;
      });
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError
          ? caught.message
          : "Could not moderate this review.",
      );
    } finally {
      setBusyId("");
    }
  }

  async function deleteReview(review: AdminReview) {
    if (!window.confirm(`Delete this review for ${review.product_name}?`)) {
      return;
    }

    setBusyId(review.id);
    setActionError("");

    try {
      await authorizedRequest(`/admin/reviews/${review.id}`, { method: "DELETE" });
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not delete this review.",
      );
    } finally {
      setBusyId("");
    }
  }

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap gap-1">
        {statuses.map((value) => (
          <button
            key={value}
            type="button"
            onClick={() => setStatus(value)}
            className={cn(
              "rounded-full px-3 py-1.5 text-[10.5px] font-semibold capitalize transition-colors",
              status === value
                ? "bg-forest text-cream"
                : "border border-border/70 bg-card text-forest/65 hover:text-forest",
            )}
          >
            {value}
          </button>
        ))}
        <span className="ml-auto self-center text-[11px] text-muted-foreground">
          {data?.total ?? 0} review{data?.total === 1 ? "" : "s"}
        </span>
      </div>

      <div className="flex flex-wrap items-center gap-2">
        <input
          value={productQuery}
          onChange={(event) => setProductQuery(event.target.value)}
          placeholder="Filter by product slug..."
          className="h-9 w-full max-w-xs rounded-full border border-border/80 bg-background px-3.5 text-[11px] outline-none focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10"
        />
        <button
          type="button"
          onClick={() => setProductFilter(productQuery.trim())}
          className="h-9 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream"
        >
          Apply filter
        </button>
        {productFilter ? (
          <button
            type="button"
            onClick={() => {
              setProductQuery("");
              setProductFilter("");
            }}
            className="h-9 rounded-full border border-border/70 px-4 text-[10.5px] font-semibold text-muted-foreground"
          >
            Clear
          </button>
        ) : null}
      </div>

      {actionError ? <AdminError message={actionError} /> : null}
      {error ? <AdminError message={error} onRetry={reload} /> : null}

      {loading && reviews.length === 0 ? (
        <AdminLoading label="Loading reviews..." />
      ) : reviews.length === 0 ? (
        <AdminPanelCard title="Reviews">
          <p className="rounded-xl bg-sand/40 px-4 py-8 text-center text-[11.5px] text-muted-foreground">
            No {status === "all" ? "" : status} reviews right now.
          </p>
        </AdminPanelCard>
      ) : (
        <div className="grid gap-3 lg:grid-cols-2">
          {reviews.map((review) => {
            const isBusy = busyId === review.id;

            return (
              <article
                key={review.id}
                className="rounded-[1.5rem] border border-border/70 bg-card p-4 shadow-xs"
              >
                <div className="flex items-start justify-between gap-3">
                  <div>
                    <div className="flex items-center gap-1">
                      {Array.from({ length: 5 }).map((_, index) => (
                        <Star
                          key={index}
                          className={cn(
                            "size-3.5",
                            index < review.rating
                              ? "fill-gold text-gold"
                              : "text-border",
                          )}
                        />
                      ))}
                      <span className="ml-1 text-[10px] text-muted-foreground">
                        {review.rating}/5
                      </span>
                    </div>
                    <p className="mt-1.5 text-[11.5px] font-semibold text-forest-deep">
                      {review.product_name}
                    </p>
                    <p className="text-[10px] text-muted-foreground">
                      {review.customer_name}
                      {review.customer_email ? ` · ${review.customer_email}` : ""}
                    </p>
                  </div>
                  <StatusBadge status={review.status} />
                </div>

                {review.title ? (
                  <p className="mt-3 text-[11.5px] font-semibold text-forest-deep">
                    {review.title}
                  </p>
                ) : null}
                <p className="mt-1 text-[11.5px] leading-5 text-muted-foreground">
                  {review.body}
                </p>

                {review.admin_reply ? (
                  <p className="mt-2 rounded-xl bg-forest/5 px-3 py-2 text-[10.5px] leading-5 text-forest/75">
                    <span className="font-semibold">Reply: </span>
                    {review.admin_reply}
                  </p>
                ) : null}

                <textarea
                  value={replies[review.id] ?? ""}
                  onChange={(event) =>
                    setReplies((current) => ({
                      ...current,
                      [review.id]: event.target.value,
                    }))
                  }
                  placeholder="Optional public reply..."
                  maxLength={2000}
                  className="mt-3 h-16 w-full resize-y rounded-xl border border-border/80 bg-background px-3 py-2 text-[11px] leading-5 outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10"
                />

                <div className="mt-2 flex flex-wrap items-center gap-1.5">
                  {review.status !== "approved" ? (
                    <button
                      type="button"
                      disabled={isBusy}
                      onClick={() => void moderate(review, "approved")}
                      className="inline-flex h-8 items-center gap-1.5 rounded-full bg-forest px-3 text-[10px] font-semibold text-cream disabled:opacity-60"
                    >
                      {isBusy ? (
                        <Loader2 className="size-3 animate-spin" />
                      ) : (
                        <Check className="size-3" />
                      )}
                      Approve
                    </button>
                  ) : null}
                  {review.status !== "rejected" ? (
                    <button
                      type="button"
                      disabled={isBusy}
                      onClick={() => void moderate(review, "rejected")}
                      className="inline-flex h-8 items-center gap-1.5 rounded-full bg-clay/10 px-3 text-[10px] font-semibold text-clay disabled:opacity-60"
                    >
                      <X className="size-3" />
                      Reject
                    </button>
                  ) : null}
                  <button
                    type="button"
                    disabled={isBusy}
                    onClick={() => void deleteReview(review)}
                    className="inline-flex h-8 items-center gap-1.5 rounded-full bg-clay/10 px-3 text-[10px] font-semibold text-clay disabled:opacity-60"
                  >
                    <Trash2 className="size-3" />
                    Delete
                  </button>
                  <span className="ml-auto text-[9.5px] text-muted-foreground">
                    {new Date(review.created_at).toLocaleDateString("en-GB", {
                      day: "2-digit",
                      month: "short",
                      year: "numeric",
                    })}
                  </span>
                </div>
              </article>
            );
          })}
        </div>
      )}
    </div>
  );
}
