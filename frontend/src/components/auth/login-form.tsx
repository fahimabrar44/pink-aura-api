"use client";

import { AlertCircle, ArrowRight, Eye, EyeOff, Loader2 } from "lucide-react";
import { useTranslations } from "next-intl";
import { useEffect, useState } from "react";

import { Link, useRouter } from "@/i18n/navigation";
import { ApiError } from "@/lib/api";
import { postAuthPath } from "@/lib/auth-redirect";
import { login, useAuth } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const emailPattern = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;
const phonePattern = /^(?:\+?91|0)?[6-9]\d{9}$/;

const inputClass =
  "h-11 w-full rounded-xl border border-border/80 bg-background px-3.5 text-[13px] text-foreground outline-none transition placeholder:text-muted-foreground/60 focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

export function LoginForm({ redirectTo }: { redirectTo?: string } = {}) {
  const t = useTranslations("Auth");
  const router = useRouter();
  const { status } = useAuth();
  const [identifier, setIdentifier] = useState("");
  const [password, setPassword] = useState("");
  const [showPassword, setShowPassword] = useState(false);
  const [error, setError] = useState("");
  const [submitting, setSubmitting] = useState(false);

  useEffect(() => {
    if (status === "authenticated") {
      router.replace(postAuthPath("/account", redirectTo));
    }
  }, [redirectTo, router, status]);

  async function handleSubmit(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setError("");

    const trimmedIdentifier = identifier.trim();
    const normalizedPhone = trimmedIdentifier.replace(/[\s-]/g, "");
    const isEmail = emailPattern.test(trimmedIdentifier);
    const isPhone = phonePattern.test(normalizedPhone);

    if (!trimmedIdentifier || (!isEmail && !isPhone)) {
      setError(t("invalidIdentifier"));
      return;
    }
    if (!password) {
      setError(t("invalidPassword"));
      return;
    }

    setSubmitting(true);

    try {
      await login(isEmail ? trimmedIdentifier : normalizedPhone, password);
      router.push(postAuthPath("/account", redirectTo));
    } catch (caught) {
      if (caught instanceof ApiError && caught.status === 401) {
        setError(t("invalidCredentials"));
      } else if (caught instanceof ApiError) {
        setError(caught.message);
      } else {
        setError(t("genericError"));
      }
    } finally {
      setSubmitting(false);
    }
  }

  return (
    <form onSubmit={handleSubmit} noValidate className="space-y-4">
      <div>
        <label
          htmlFor="login-identifier"
          className="mb-1.5 block text-[11px] font-semibold text-forest-deep"
        >
          {t("identifier")}
        </label>
        <input
          id="login-identifier"
          name="identifier"
          type="text"
          inputMode="email"
          autoComplete="username"
          value={identifier}
          onChange={(event) => {
            setIdentifier(event.target.value);
            if (error) setError("");
          }}
          placeholder={t("identifierPlaceholder")}
          className={inputClass}
          aria-invalid={Boolean(error)}
          required
        />
      </div>

      <div>
        <div className="mb-1.5 flex items-center justify-between">
          <label
            htmlFor="login-password"
            className="text-[11px] font-semibold text-forest-deep"
          >
            {t("password")}
          </label>
          <Link
            href="/auth/forgot-password"
            className="text-[10px] font-medium text-forest/55 underline-offset-4 hover:text-forest hover:underline"
          >
            {t("forgot")}
          </Link>
        </div>
        <div className="relative">
          <input
            id="login-password"
            name="password"
            type={showPassword ? "text" : "password"}
            autoComplete="current-password"
            value={password}
            onChange={(event) => {
              setPassword(event.target.value);
              if (error) setError("");
            }}
            placeholder="••••••••"
            className={cn(inputClass, "pr-11")}
            aria-invalid={Boolean(error)}
            required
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
      </div>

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
        {submitting ? t("signingIn") : t("signIn")}
      </button>

      <p className="text-center text-[11px] text-muted-foreground">
        {t("noAccount")}{" "}
        <Link
          href="/auth/register"
          className="font-semibold text-forest underline-offset-4 hover:underline"
        >
          {t("registerCta")}
        </Link>
      </p>
    </form>
  );
}
