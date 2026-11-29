"use client";

import { AlertCircle, ArrowRight, Eye, EyeOff, Loader2 } from "lucide-react";
import { useTranslations } from "next-intl";
import { useEffect, useState } from "react";

import { Link, useRouter } from "@/i18n/navigation";
import { ApiError } from "@/lib/api";
import { postAuthPath } from "@/lib/auth-redirect";
import { register, useAuth } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const emailPattern = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;
const phonePattern = /^(?:\+?88)?01[3-9]\d{8}$/;

const inputClass =
  "h-11 w-full rounded-xl border border-border/80 bg-background px-3.5 text-[13px] text-foreground outline-none transition placeholder:text-muted-foreground/60 focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

export function RegisterForm({ redirectTo }: { redirectTo?: string } = {}) {
  const t = useTranslations("Auth");
  const router = useRouter();
  const { status } = useAuth();
  const [form, setForm] = useState({
    fullName: "",
    email: "",
    phone: "",
    password: "",
    confirmPassword: "",
  });
  const [showPassword, setShowPassword] = useState(false);
  const [accepted, setAccepted] = useState(false);
  const [error, setError] = useState("");
  const [submitting, setSubmitting] = useState(false);

  useEffect(() => {
    if (status === "authenticated") {
      router.replace(postAuthPath("/account", redirectTo));
    }
  }, [redirectTo, router, status]);

  function update(field: keyof typeof form, value: string) {
    setForm((current) => ({ ...current, [field]: value }));
    if (error) setError("");
  }

  async function handleSubmit(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setError("");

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
    if (form.password.length < 8) {
      setError(t("invalidPassword"));
      return;
    }
    if (form.password !== form.confirmPassword) {
      setError(t("passwordMismatch"));
      return;
    }
    if (!accepted) {
      setError(t("termsAccept"));
      return;
    }

    setSubmitting(true);

    try {
      await register({
        full_name: fullName,
        ...(email ? { email } : {}),
        ...(phone ? { phone } : {}),
        password: form.password,
      });
      router.push(postAuthPath("/account", redirectTo));
    } catch (caught) {
      if (caught instanceof ApiError && caught.code === "EMAIL_TAKEN") {
        setError(t("emailTaken"));
      } else if (caught instanceof ApiError && caught.code === "PHONE_TAKEN") {
        setError(t("phoneTaken"));
      } else {
        setError(caught instanceof ApiError ? caught.message : t("genericError"));
      }
    } finally {
      setSubmitting(false);
    }
  }

  return (
    <form onSubmit={handleSubmit} noValidate className="space-y-4">
      <div>
        <label
          htmlFor="register-name"
          className="mb-1.5 block text-[11px] font-semibold text-forest-deep"
        >
          {t("fullName")}
        </label>
        <input
          id="register-name"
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
          <label
            htmlFor="register-email"
            className="mb-1.5 block text-[11px] font-semibold text-forest-deep"
          >
            {t("emailOptional")}
          </label>
          <input
            id="register-email"
            name="email"
            type="email"
            autoComplete="email"
            value={form.email}
            onChange={(event) => update("email", event.target.value)}
            className={inputClass}
            placeholder="you@example.com"
          />
        </div>
        <div>
          <label
            htmlFor="register-phone"
            className="mb-1.5 block text-[11px] font-semibold text-forest-deep"
          >
            {t("phoneOptional")}
          </label>
          <input
            id="register-phone"
            name="phone"
            type="tel"
            autoComplete="tel"
            value={form.phone}
            onChange={(event) => update("phone", event.target.value)}
            className={inputClass}
            placeholder="01XXXXXXXXX"
          />
        </div>
      </div>
      <p className="-mt-1 text-[10px] text-muted-foreground">{t("contactHint")}</p>

      <div className="grid gap-4 sm:grid-cols-2">
        <div>
          <label
            htmlFor="register-password"
            className="mb-1.5 block text-[11px] font-semibold text-forest-deep"
          >
            {t("password")}
          </label>
          <div className="relative">
            <input
              id="register-password"
              name="password"
              type={showPassword ? "text" : "password"}
              autoComplete="new-password"
              value={form.password}
              onChange={(event) => update("password", event.target.value)}
              className={cn(inputClass, "pr-11")}
              required
              minLength={8}
            />
            <button
              type="button"
              onClick={() => setShowPassword((value) => !value)}
              aria-label={showPassword ? t("hidePassword") : t("showPassword")}
              className="absolute right-1.5 top-1/2 flex size-8 -translate-y-1/2 items-center justify-center rounded-full text-muted-foreground transition-colors hover:bg-forest/5 hover:text-forest"
            >
              {showPassword ? (
                <EyeOff className="size-4" />
              ) : (
                <Eye className="size-4" />
              )}
            </button>
          </div>
          <p className="mt-1 text-[10px] text-muted-foreground">{t("passwordHint")}</p>
        </div>
        <div>
          <label
            htmlFor="register-confirm"
            className="mb-1.5 block text-[11px] font-semibold text-forest-deep"
          >
            {t("confirmPassword")}
          </label>
          <input
            id="register-confirm"
            name="confirmPassword"
            type={showPassword ? "text" : "password"}
            autoComplete="new-password"
            value={form.confirmPassword}
            onChange={(event) => update("confirmPassword", event.target.value)}
            className={inputClass}
            required
            minLength={8}
          />
        </div>
      </div>

      <label className="flex cursor-pointer items-start gap-2.5 text-[11px] leading-5 text-muted-foreground">
        <input
          type="checkbox"
          checked={accepted}
          onChange={(event) => {
            setAccepted(event.target.checked);
            if (error) setError("");
          }}
          className="mt-0.5 size-3.5 accent-forest"
        />
        <span>
          {t("termsAccept")}{" "}
          <Link
            href="/info/terms"
            className="font-medium text-forest underline underline-offset-2"
          >
            {t("termsLink")}
          </Link>{" "}
          /{" "}
          <Link
            href="/info/privacy"
            className="font-medium text-forest underline underline-offset-2"
          >
            {t("privacyLink")}
          </Link>
        </span>
      </label>

      <div aria-live="polite" className="min-h-4">
        {error ? (
          <p className="flex items-start gap-1.5 text-[11px] font-medium text-clay">
            <AlertCircle className="mt-0.5 size-3.5 shrink-0" />
            {error}
          </p>
        ) : null}
      </div>

      <button
        type="submit"
        disabled={submitting}
        className="inline-flex h-11 w-full items-center justify-center gap-2 rounded-full bg-forest text-[13px] font-semibold text-cream transition-colors hover:bg-forest-deep disabled:cursor-wait disabled:opacity-70"
      >
        {submitting ? (
          <Loader2 className="size-4 animate-spin" />
        ) : (
          <ArrowRight className="size-4" />
        )}
        {submitting ? t("creatingAccount") : t("createAccount")}
      </button>

      <p className="text-center text-[11px] text-muted-foreground">
        {t("haveAccount")}{" "}
        <Link
          href="/auth/login"
          className="font-semibold text-forest underline-offset-4 hover:underline"
        >
          {t("loginCta")}
        </Link>
      </p>
    </form>
  );
}
