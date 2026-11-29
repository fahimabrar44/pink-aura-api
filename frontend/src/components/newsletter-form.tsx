"use client";

import { ArrowRight, CheckCircle2, Loader2 } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useState } from "react";

import { apiRequest, ApiError } from "@/lib/api";
import { cn } from "@/lib/utils";

const emailPattern = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;

export function NewsletterForm() {
  const t = useTranslations("Newsletter");
  const locale = useLocale();
  const [email, setEmail] = useState("");
  const [status, setStatus] = useState<
    "idle" | "submitting" | "success" | "error"
  >("idle");
  const [error, setError] = useState("");

  async function handleSubmit(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();

    if (!emailPattern.test(email.trim())) {
      setStatus("error");
      setError(t("invalid"));
      return;
    }

    setStatus("submitting");
    setError("");

    try {
      await apiRequest("/newsletter", {
        method: "POST",
        body: { email: email.trim(), locale },
      });
      setStatus("success");
      setEmail("");
    } catch (caught) {
      setStatus("error");
      setError(caught instanceof ApiError ? caught.message : t("error"));
    }
  }

  return (
    <div>
      <form
        onSubmit={handleSubmit}
        className="flex flex-col gap-2 sm:flex-row"
        noValidate
      >
        <label htmlFor="newsletter-email" className="sr-only">
          {t("placeholder")}
        </label>
        <input
          id="newsletter-email"
          type="email"
          name="email"
          autoComplete="email"
          value={email}
          onChange={(event) => {
            setEmail(event.target.value);
            if (status !== "idle") {
              setStatus("idle");
              setError("");
            }
          }}
          placeholder={t("placeholder")}
          aria-invalid={status === "error"}
          aria-describedby="newsletter-status"
          className={cn(
            "h-11 min-w-0 flex-1 rounded-full border bg-cream px-4 text-[13px] text-forest-deep shadow-sm outline-none transition placeholder:text-forest/40 focus-visible:ring-3 focus-visible:ring-gold/60 sm:h-12 sm:px-5",
            status === "error"
              ? "border-clay ring-2 ring-clay/40"
              : "border-transparent",
          )}
        />
        <button
          type="submit"
          disabled={status === "submitting"}
          className="inline-flex h-11 shrink-0 items-center justify-center gap-2 rounded-full bg-gold px-5 text-[13px] font-bold text-forest-deep transition-colors hover:bg-[#a45f6a] focus-visible:outline-none focus-visible:ring-3 focus-visible:ring-cream/50 disabled:cursor-wait disabled:opacity-70 sm:h-12 sm:px-6"
        >
          {status === "submitting" ? (
            <Loader2 className="size-4 animate-spin" />
          ) : (
            <ArrowRight className="size-4" strokeWidth={2.2} />
          )}
          {t("button")}
        </button>
      </form>

      <div id="newsletter-status" aria-live="polite" className="min-h-4">
        {status === "success" ? (
          <p className="mt-1.5 flex items-center gap-1.5 text-[11px] text-gold">
            <CheckCircle2 className="size-3.5" />
            {t("success")}
          </p>
        ) : null}
        {status === "error" ? (
          <p className="mt-1.5 text-[11px] text-[#f8c8d6]">{error}</p>
        ) : null}
      </div>

      <p className="mt-1 text-[10px] leading-5 text-cream/40">{t("note")}</p>
    </div>
  );
}

