"use client";

import {
  AlertCircle,
  Loader2,
  MapPin,
  Pencil,
  Plus,
  Star,
  Trash2,
} from "lucide-react";
import { useTranslations } from "next-intl";
import { useCallback, useEffect, useState } from "react";

import {
  ApiError,
  type Address,
  type AddressInput,
} from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { divisions } from "@/lib/bd-geo";
import { cn } from "@/lib/utils";

const phonePattern = /^(?:\+?88)?01[3-9]\d{8}$/;

const inputClass =
  "h-11 w-full rounded-xl border border-border/80 bg-background px-3.5 text-[13px] text-foreground outline-none transition placeholder:text-muted-foreground/60 focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

export function AddressesView() {
  const t = useTranslations("Account");
  const [addresses, setAddresses] = useState<Address[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState("");
  const [editor, setEditor] = useState<Address | "new" | null>(null);

  const loadAddresses = useCallback(async () => {
    try {
      const response = await authorizedRequest<{ addresses: Address[] }>(
        "/account/addresses",
      );
      setAddresses(response.addresses ?? []);
      setError("");
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : t("invalidContact"));
    } finally {
      setLoading(false);
    }
  }, [t]);

  useEffect(() => {
    // The async loader only sets state after its first await.
    // eslint-disable-next-line react-hooks/set-state-in-effect
    void loadAddresses();
  }, [loadAddresses]);

  async function handleDelete(address: Address) {
    if (!window.confirm(t("deleteAddressConfirm"))) {
      return;
    }

    try {
      await authorizedRequest(`/account/addresses/${address.id}`, {
        method: "DELETE",
      });
      await loadAddresses();
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : t("invalidContact"));
    }
  }

  return (
    <div className="space-y-4">
      <div className="flex flex-wrap items-center justify-between gap-3 rounded-[1.4rem] border border-border/70 bg-card p-4 shadow-xs sm:p-5">
        <div>
          <h2 className="font-display text-xl font-semibold text-forest-deep">
            {t("addressesTitle")}
          </h2>
          <p className="mt-0.5 text-[11.5px] text-muted-foreground">
            {t("addressesDescription")}
          </p>
        </div>
        <button
          type="button"
          onClick={() => setEditor("new")}
          className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[11px] font-semibold text-cream transition-colors hover:bg-forest-deep"
        >
          <Plus className="size-3.5" />
          {t("addAddress")}
        </button>
      </div>

      {error ? (
        <p className="flex items-start gap-1.5 rounded-xl bg-clay/5 px-3 py-2.5 text-[11px] font-medium text-clay">
          <AlertCircle className="mt-0.5 size-3.5 shrink-0" />
          {error}
        </p>
      ) : null}

      {editor ? (
        <AddressEditor
          key={editor === "new" ? "new" : editor.id}
          initial={editor === "new" ? undefined : editor}
          onCancel={() => setEditor(null)}
          onSaved={async () => {
            setEditor(null);
            await loadAddresses();
          }}
        />
      ) : null}

      {loading ? (
        <div className="space-y-2">
          {Array.from({ length: 2 }).map((_, index) => (
            <div
              key={index}
              className="h-28 animate-pulse rounded-[1.4rem] border border-border/60 bg-card"
            />
          ))}
        </div>
      ) : addresses.length === 0 ? (
        <div className="rounded-[1.5rem] border border-dashed border-forest/15 bg-card/60 px-5 py-12 text-center">
          <MapPin className="mx-auto size-7 text-forest/25" strokeWidth={1.5} />
          <p className="mt-3 font-display text-lg font-semibold text-forest-deep">
            {t("noAddresses")}
          </p>
          <p className="mx-auto mt-1 max-w-sm text-[11.5px] leading-5 text-muted-foreground">
            {t("noAddressesDescription")}
          </p>
          <button
            type="button"
            onClick={() => setEditor("new")}
            className="mt-4 inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[11px] font-semibold text-cream"
          >
            <Plus className="size-3.5" />
            {t("addAddress")}
          </button>
        </div>
      ) : (
        <ul className="grid gap-3 sm:grid-cols-2">
          {addresses.map((address) => (
            <li
              key={address.id}
              className="flex flex-col rounded-[1.4rem] border border-border/70 bg-card p-4 shadow-xs"
            >
              <div className="flex items-start justify-between gap-3">
                <div className="flex items-center gap-2">
                  <span className="flex size-8 items-center justify-center rounded-full bg-forest/8 text-forest">
                    <MapPin className="size-4" strokeWidth={1.8} />
                  </span>
                  <div>
                    <p className="text-[11.5px] font-semibold text-forest-deep">
                      {address.label || t("emptyAddressLabel")}
                    </p>
                    {address.is_default ? (
                      <span className="mt-0.5 inline-flex items-center gap-1 rounded-full bg-gold/20 px-1.5 py-0.5 text-[8px] font-bold uppercase tracking-[0.1em] text-forest-deep">
                        <Star className="size-2.5 fill-forest-deep" />
                        {t("default")}
                      </span>
                    ) : null}
                  </div>
                </div>
                <div className="flex items-center gap-1">
                  <button
                    type="button"
                    onClick={() => setEditor(address)}
                    aria-label={t("edit")}
                    className="flex size-7 items-center justify-center rounded-full text-muted-foreground transition-colors hover:bg-forest/5 hover:text-forest"
                  >
                    <Pencil className="size-3.5" />
                  </button>
                  <button
                    type="button"
                    onClick={() => handleDelete(address)}
                    aria-label={t("delete")}
                    className="flex size-7 items-center justify-center rounded-full text-muted-foreground transition-colors hover:bg-clay/10 hover:text-clay"
                  >
                    <Trash2 className="size-3.5" />
                  </button>
                </div>
              </div>

              <p className="mt-3 text-[12px] font-semibold text-forest-deep">
                {address.recipient}
              </p>
              <p className="mt-1 text-[11px] leading-5 text-muted-foreground">
                {address.address_line}, {address.thana}, {address.district},{" "}
                {address.division}
                {address.postcode ? ` - ${address.postcode}` : ""}
              </p>
              <p className="mt-1 text-[11px] text-muted-foreground">
                {address.phone}
              </p>
            </li>
          ))}
        </ul>
      )}
    </div>
  );
}

function AddressEditor({
  initial,
  onSaved,
  onCancel,
}: {
  initial?: Address;
  onSaved: () => void | Promise<void>;
  onCancel: () => void;
}) {
  const t = useTranslations("Account");
  const [form, setForm] = useState({
    label: initial?.label ?? "",
    recipient: initial?.recipient ?? "",
    phone: initial?.phone ?? "",
    division: initial?.division ?? "Dhaka",
    district: initial?.district ?? "",
    thana: initial?.thana ?? "",
    address_line: initial?.address_line ?? "",
    postcode: initial?.postcode ?? "",
    is_default: initial?.is_default ?? false,
  });
  const [saving, setSaving] = useState(false);
  const [error, setError] = useState("");

  function update<K extends keyof typeof form>(field: K, value: (typeof form)[K]) {
    setForm((current) => ({ ...current, [field]: value }));
    if (error) setError("");
  }

  async function handleSubmit(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setError("");

    const recipient = form.recipient.trim();
    const phone = form.phone.replace(/[\s-]/g, "");
    const addressLine = form.address_line.trim();

    if (
      !recipient ||
      !addressLine ||
      !form.district.trim() ||
      !form.thana.trim() ||
      !form.division
    ) {
      setError(t("addressFormDescription"));
      return;
    }
    if (!phonePattern.test(phone)) {
      setError(t("invalidContact"));
      return;
    }

    const body: AddressInput = {
      label: form.label.trim() || t("emptyAddressLabel"),
      recipient,
      phone,
      division: form.division,
      district: form.district.trim(),
      thana: form.thana.trim(),
      address_line: addressLine,
      postcode: form.postcode.trim() || null,
      is_default: form.is_default,
    };

    setSaving(true);

    try {
      if (initial) {
        await authorizedRequest(`/account/addresses/${initial.id}`, {
          method: "PATCH",
          body,
        });
      } else {
        await authorizedRequest("/account/addresses", {
          method: "POST",
          body,
        });
      }
      await onSaved();
    } catch (caught) {
      setError(caught instanceof ApiError ? caught.message : t("invalidContact"));
    } finally {
      setSaving(false);
    }
  }

  return (
    <form
      onSubmit={handleSubmit}
      noValidate
      className="rounded-[1.5rem] border border-forest/15 bg-card p-4 shadow-sm sm:p-5"
    >
      <div className="flex items-start justify-between gap-3">
        <div>
          <h3 className="font-display text-lg font-semibold text-forest-deep">
            {initial ? t("addressEditTitle") : t("addressFormTitle")}
          </h3>
          <p className="mt-0.5 text-[11px] text-muted-foreground">
            {t("addressFormDescription")}
          </p>
        </div>
        <button
          type="button"
          onClick={onCancel}
          className="text-[10.5px] font-semibold text-muted-foreground hover:text-forest"
        >
          {t("cancel")}
        </button>
      </div>

      <div className="mt-4 grid gap-3 sm:grid-cols-2">
        <div>
          <label className="mb-1 block text-[10.5px] font-semibold text-forest-deep" htmlFor="address-label">
            {t("addressLabel")}
          </label>
          <input
            id="address-label"
            value={form.label}
            onChange={(event) => update("label", event.target.value)}
            placeholder={t("emptyAddressLabel")}
            className={inputClass}
          />
        </div>
        <div>
          <label className="mb-1 block text-[10.5px] font-semibold text-forest-deep" htmlFor="address-recipient">
            {t("recipient")}
          </label>
          <input
            id="address-recipient"
            value={form.recipient}
            onChange={(event) => update("recipient", event.target.value)}
            className={inputClass}
            autoComplete="name"
            required
          />
        </div>
        <div>
          <label className="mb-1 block text-[10.5px] font-semibold text-forest-deep" htmlFor="address-phone">
            {t("addressPhone")}
          </label>
          <input
            id="address-phone"
            type="tel"
            value={form.phone}
            onChange={(event) => update("phone", event.target.value)}
            className={inputClass}
            autoComplete="tel"
            placeholder="01XXXXXXXXX"
            required
          />
        </div>
        <div>
          <label className="mb-1 block text-[10.5px] font-semibold text-forest-deep" htmlFor="address-division">
            {t("division")}
          </label>
          <select
            id="address-division"
            value={form.division}
            onChange={(event) => update("division", event.target.value)}
            className={cn(inputClass, "appearance-none")}
          >
            {divisions.map((division) => (
              <option key={division.value} value={division.value}>
                {division.label.bn} / {division.label.en}
              </option>
            ))}
          </select>
        </div>
        <div>
          <label className="mb-1 block text-[10.5px] font-semibold text-forest-deep" htmlFor="address-district">
            {t("district")}
          </label>
          <input
            id="address-district"
            value={form.district}
            onChange={(event) => update("district", event.target.value)}
            className={inputClass}
            required
          />
        </div>
        <div>
          <label className="mb-1 block text-[10.5px] font-semibold text-forest-deep" htmlFor="address-thana">
            {t("thana")}
          </label>
          <input
            id="address-thana"
            value={form.thana}
            onChange={(event) => update("thana", event.target.value)}
            className={inputClass}
            required
          />
        </div>
        <div className="sm:col-span-2">
          <label className="mb-1 block text-[10.5px] font-semibold text-forest-deep" htmlFor="address-line">
            {t("addressLine")}
          </label>
          <textarea
            id="address-line"
            value={form.address_line}
            onChange={(event) => update("address_line", event.target.value)}
            className={cn(inputClass, "h-auto min-h-20 resize-y py-2.5 leading-5")}
            autoComplete="street-address"
            required
          />
        </div>
        <div>
          <label className="mb-1 block text-[10.5px] font-semibold text-forest-deep" htmlFor="address-postcode">
            {t("postcode")}
          </label>
          <input
            id="address-postcode"
            value={form.postcode}
            onChange={(event) => update("postcode", event.target.value)}
            className={inputClass}
            autoComplete="postal-code"
          />
        </div>
        <label className="flex items-center gap-2 self-end pb-2 text-[11px] text-muted-foreground">
          <input
            type="checkbox"
            checked={form.is_default}
            onChange={(event) => update("is_default", event.target.checked)}
            className="size-3.5 accent-forest"
          />
          {t("setDefault")}
        </label>
      </div>

      <div aria-live="polite" className="mt-2 min-h-4">
        {error ? (
          <p className="flex items-center gap-1.5 text-[10.5px] font-medium text-clay">
            <AlertCircle className="size-3.5" />
            {error}
          </p>
        ) : null}
      </div>

      <div className="mt-1 flex flex-wrap gap-2">
        <button
          type="submit"
          disabled={saving}
          className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[11px] font-semibold text-cream disabled:cursor-wait disabled:opacity-70"
        >
          {saving ? <Loader2 className="size-3.5 animate-spin" /> : null}
          {saving ? t("saving") : t("save")}
        </button>
        <button
          type="button"
          onClick={onCancel}
          className="inline-flex h-9 items-center rounded-full border border-border/80 px-4 text-[11px] font-semibold text-muted-foreground hover:bg-forest/5"
        >
          {t("cancel")}
        </button>
      </div>
    </form>
  );
}
