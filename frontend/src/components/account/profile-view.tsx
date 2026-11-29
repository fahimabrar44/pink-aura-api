"use client";

import { AlertCircle, BadgeCheck, CheckCircle2, Loader2 } from "lucide-react";
import { useTranslations } from "next-intl";
import { useState } from "react";

import {
  ApiError,
  type ApiUser,
} from "@/lib/api";
import { authorizedRequest, updateUser, useAuth } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const emailPattern = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;
const phonePattern = /^(?:\+?91|0)?[6-9]\d{9}$/;

const inputClass =
  "h-11 w-full rounded-xl border border-border/80 bg-background px-3.5 text-[13px] text-foreground outline-none transition placeholder:text-muted-foreground/60 focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

function VerificationBadge({
  verified,
  label,
}: {
  verified: boolean;
  label: string;
}) {
  return (
    <span
      className={cn(
        "inline-flex items-center gap-1 rounded-full px-2 py-0.5 text-[9px] font-semibold",
        verified
          ? "bg-emerald-600/10 text-emerald-700"
          : "bg-muted text-muted-foreground",
      )}
    >
      <BadgeCheck className="size-3" />
      {label}
    </span>
  );
}

export function ProfileView() {
  const t = useTranslations("Account");
  const { user } = useAuth();
  const [form, setForm] = useState({
    fullName: user?.full_name ?? "",
    email: user?.email ?? "",
    phone: user?.phone ?? "",
  });
  const [saving, setSaving] = useState(false);
  const [message, setMessage] = useState("");
  const [error, setError] = useState("");

  if (!user) {
    return null;
  }

  function update(field: keyof typeof form, value: string) {
    setForm((current) => ({ ...current, [field]: value }));
    if (error) setError("");
    if (message) setMessage("");
  }

  async function handleSubmit(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setError("");
    setMessage("");
    const fullName = form.fullName.trim();
    const email = form.email.trim();
    const phone = form.phone.replace(/[\s-]/g, "");

    if (!fullName) {
      setError(t("invalidName"));
      return;
    }
    if (!email && !phone) {
      setError(t("invalidContact"));
      return;
    }
    if (email && !emailPattern.test(email)) {
      setError(t("invalidContact"));
      return;
    }
    if (phone && !phonePattern.test(phone)) {
      setError(t("invalidContact"));
      return;
    }

    setSaving(true);

    try {
      const response = await authorizedRequest<{ user: ApiUser }>(
        "/account/profile",
        {
          method: "PATCH",
          body: {
            full_name: fullName,
            email: email || null,
            phone: phone || null,
          },
        },
      );
      updateUser(response.user);
      setMessage(t("profileSaved"));
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : t("loginRequired"));
    } finally {
      setSaving(false);
    }
  }

  return (
    <div className="rounded-[1.5rem] border border-border/70 bg-card p-4 shadow-xs sm:p-6">
      <h2 className="font-display text-xl font-semibold text-forest-deep">
        {t("profileTitle")}
      </h2>
      <p className="mt-0.5 text-[11.5px] text-muted-foreground">
        {t("profileDescription")}
      </p>

      <form onSubmit={handleSubmit} noValidate className="mt-5 max-w-xl space-y-4">
        <div>
          <label
            htmlFor="profile-name"
            className="mb-1.5 block text-[11px] font-semibold text-forest-deep"
          >
            {t("fullName")}
          </label>
          <input
            id="profile-name"
            name="name"
            autoComplete="name"
            value={form.fullName}
            onChange={(event) => update("fullName", event.target.value)}
            className={inputClass}
            required
          />
        </div>

        <div className="grid gap-4 sm:grid-cols-2">
          <div>
            <div className="mb-1.5 flex items-center justify-between gap-2">
              <label
                htmlFor="profile-email"
                className="text-[11px] font-semibold text-forest-deep"
              >
                {t("emailLabel")}
              </label>
              <VerificationBadge
                verified={Boolean(user.email_verified_at)}
                label={
                  user.email_verified_at ? t("emailVerified") : t("notVerified")
                }
              />
            </div>
            <input
              id="profile-email"
              name="email"
              type="email"
              autoComplete="email"
              value={form.email}
              onChange={(event) => update("email", event.target.value)}
              className={inputClass}
            />
          </div>

          <div>
            <div className="mb-1.5 flex items-center justify-between gap-2">
              <label
                htmlFor="profile-phone"
                className="text-[11px] font-semibold text-forest-deep"
              >
                {t("phoneLabel")}
              </label>
              <VerificationBadge
                verified={Boolean(user.phone_verified_at)}
                label={
                  user.phone_verified_at ? t("phoneVerified") : t("notVerified")
                }
              />
            </div>
            <input
              id="profile-phone"
              name="phone"
              type="tel"
              autoComplete="tel"
              value={form.phone}
              onChange={(event) => update("phone", event.target.value)}
              className={inputClass}
            />
          </div>
        </div>

        <div aria-live="polite" className="min-h-4">
          {error ? (
            <p className="flex items-start gap-1.5 text-[11px] font-medium text-clay">
              <AlertCircle className="mt-0.5 size-3.5 shrink-0" />
              {error}
            </p>
          ) : null}
          {message ? (
            <p className="flex items-center gap-1.5 text-[11px] font-medium text-emerald-700">
              <CheckCircle2 className="size-3.5" />
              {message}
            </p>
          ) : null}
        </div>

        <button
          type="submit"
          disabled={saving}
          className="inline-flex h-10 items-center justify-center gap-2 rounded-full bg-forest px-5 text-[12px] font-semibold text-cream transition-colors hover:bg-forest-deep disabled:cursor-wait disabled:opacity-70"
        >
          {saving ? <Loader2 className="size-4 animate-spin" /> : null}
          {saving ? t("saving") : t("save")}
        </button>
      </form>
    </div>
  );
}
