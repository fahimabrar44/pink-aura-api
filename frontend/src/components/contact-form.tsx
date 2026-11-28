"use client";

import { ArrowRight, CheckCircle2, Loader2 } from "lucide-react";
import { useTranslations } from "next-intl";
import { useState } from "react";

import {
  apiRequest,
  ApiError,
} from "@/lib/api";
import { cn } from "@/lib/utils";

const emailPattern = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;

export function ContactForm() {
  const t = useTranslations("ContactPage");
  const [form, setForm] = useState({
    name: "",
    email: "",
    phone: "",
    subject: "",
    message: "",
  });
  const [status, setStatus] = useState<
    "idle" | "sending" | "success" | "error"
  >("idle");
  const [errorMessage, setErrorMessage] = useState("");

  function update(field: keyof typeof form, value: string) {
    setForm((current) => ({ ...current, [field]: value }));
    if (status === "error") {
      setStatus("idle");
      setErrorMessage("");
    }
  }

  async function handleSubmit(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();

    if (
      !form.name.trim() ||
      !form.subject.trim() ||
      form.message.trim().length < 10 ||
      !emailPattern.test(form.email.trim())
    ) {
      setStatus("error");
      setErrorMessage(t("requiredHint"));
      return;
    }

    setStatus("sending");
    setErrorMessage("");

    try {
      await apiRequest("/contact", {
        method: "POST",
        body: {
          name: form.name.trim(),
          email: form.email.trim(),
          phone: form.phone.trim() || undefined,
          subject: form.subject.trim(),
          message: form.message.trim(),
        },
      });
      setStatus("success");
      setForm({ name: "", email: "", phone: "", subject: "", message: "" });
    } catch (error) {
      setStatus("error");
      setErrorMessage(
        error instanceof ApiError
          ? error.message
          : t("error"),
      );
    }
  }

  if (status === "success") {
    return (
      <div className="flex h-full flex-col items-center justify-center rounded-[1.6rem] bg-forest/5 px-6 py-14 text-center">
        <span className="flex size-14 items-center justify-center rounded-full bg-forest text-cream">
          <CheckCircle2 className="size-6" strokeWidth={1.8} />
        </span>
        <h3 className="mt-5 font-display text-2xl font-semibold text-forest-deep">
          {t("successTitle")}
        </h3>
        <p className="mt-2 max-w-sm text-[13px] leading-6 text-muted-foreground">
          {t("successDescription")}
        </p>
        <button
          type="button"
          onClick={() => setStatus("idle")}
          className="mt-5 text-[12px] font-semibold text-forest underline underline-offset-4"
        >
          {t("submit")}
        </button>
      </div>
    );
  }

  const inputClass =
    "h-11 w-full rounded-xl border border-border/80 bg-background px-3.5 text-[13px] text-foreground outline-none transition placeholder:text-muted-foreground/60 focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

  return (
    <form onSubmit={handleSubmit} noValidate className="space-y-4">
      <div className="grid gap-4 sm:grid-cols-2">
        <div>
          <label htmlFor="contact-name" className="mb-1.5 block text-[11px] font-semibold text-forest-deep">
            {t("name")} <span className="text-clay">*</span>
          </label>
          <input
            id="contact-name"
            name="name"
            autoComplete="name"
            value={form.name}
            onChange={(event) => update("name", event.target.value)}
            className={inputClass}
            required
          />
        </div>
        <div>
          <label htmlFor="contact-email" className="mb-1.5 block text-[11px] font-semibold text-forest-deep">
            {t("email")} <span className="text-clay">*</span>
          </label>
          <input
            id="contact-email"
            name="email"
            type="email"
            autoComplete="email"
            value={form.email}
            onChange={(event) => update("email", event.target.value)}
            className={inputClass}
            required
          />
        </div>
      </div>

      <div className="grid gap-4 sm:grid-cols-2">
        <div>
          <label htmlFor="contact-phone" className="mb-1.5 block text-[11px] font-semibold text-forest-deep">
            {t("phone")}
          </label>
          <input
            id="contact-phone"
            name="phone"
            type="tel"
            autoComplete="tel"
            value={form.phone}
            onChange={(event) => update("phone", event.target.value)}
            className={inputClass}
          />
        </div>
        <div>
          <label htmlFor="contact-subject" className="mb-1.5 block text-[11px] font-semibold text-forest-deep">
            {t("subject")} <span className="text-clay">*</span>
          </label>
          <input
            id="contact-subject"
            name="subject"
            value={form.subject}
            onChange={(event) => update("subject", event.target.value)}
            className={inputClass}
            required
          />
        </div>
      </div>

      <div>
        <label htmlFor="contact-message" className="mb-1.5 block text-[11px] font-semibold text-forest-deep">
          {t("message")} <span className="text-clay">*</span>
        </label>
        <textarea
          id="contact-message"
          name="message"
          rows={5}
          value={form.message}
          onChange={(event) => update("message", event.target.value)}
          className={cn(inputClass, "h-auto min-h-32 resize-y py-3 leading-6")}
          required
          minLength={10}
        />
      </div>

      <div aria-live="polite" className="min-h-4">
        {status === "error" ? (
          <p className="text-[11px] font-medium text-clay">{errorMessage}</p>
        ) : null}
      </div>

      <div className="flex flex-col gap-3 border-t border-border/70 pt-4 sm:flex-row sm:items-center sm:justify-between">
        <p className="text-[10px] leading-5 text-muted-foreground">
          {t("requiredHint")}
        </p>
        <button
          type="submit"
          disabled={status === "sending"}
          className="inline-flex h-11 shrink-0 items-center justify-center gap-2 rounded-full bg-forest px-6 text-[13px] font-semibold text-cream transition-colors hover:bg-forest-deep disabled:cursor-wait disabled:opacity-70"
        >
          {status === "sending" ? (
            <Loader2 className="size-4 animate-spin" />
          ) : (
            <ArrowRight className="size-4" />
          )}
          {status === "sending" ? t("sending") : t("submit")}
        </button>
      </div>
    </form>
  );
}
