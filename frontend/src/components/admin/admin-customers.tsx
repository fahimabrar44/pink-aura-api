"use client";

import { Loader2, Mail, X } from "lucide-react";
import { useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminSearch,
  AdminTable,
  Money,
  StatusBadge,
  useAdminData,
} from "@/components/admin/admin-ui";
import {
  ApiError,
  type AdminCustomer,
  type AdminCustomerDetail,
  type PaginatedResponse,
} from "@/lib/api";
import { authorizedRequest, useAuth } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const inputClass =
  "h-9 w-full rounded-xl border border-border/80 bg-background px-3 text-[11.5px] outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

type EmailResult = {
  email: {
    to: string;
    customer_name: string;
    sent: boolean;
    queued: boolean;
    delivery: string;
    message: string;
  };
};

export function AdminCustomers() {
  const { user } = useAuth();
  const [search, setSearch] = useState("");
  const [query, setQuery] = useState("");
  const [detail, setDetail] = useState<AdminCustomerDetail | null>(null);
  const [detailLoading, setDetailLoading] = useState(false);
  const [actionError, setActionError] = useState("");
  const [saving, setSaving] = useState(false);
  const [mailing, setMailing] = useState(false);
  const [mailResult, setMailResult] = useState<EmailResult["email"] | null>(null);
  const [profile, setProfile] = useState({
    full_name: "",
    email: "",
    phone: "",
    status: "active",
    role: "customer",
  });
  const [mail, setMail] = useState({ subject: "", body: "" });

  const params = new URLSearchParams({ limit: "100" });

  if (query) {
    params.set("q", query);
  }

  const { data, loading, error, reload } = useAdminData<
    PaginatedResponse<"customers", AdminCustomer>
  >(`/admin/customers?${params.toString()}`);

  const customers = data?.customers ?? [];

  async function openCustomer(customer: AdminCustomer) {
    setDetailLoading(true);
    setActionError("");
    setMailResult(null);

    try {
      const response = await authorizedRequest<{ customer: AdminCustomerDetail }>(
        `/admin/customers/${customer.id}`,
      );
      setDetail(response.customer);
      setProfile({
        full_name: response.customer.full_name,
        email: response.customer.email ?? "",
        phone: response.customer.phone ?? "",
        status: response.customer.status,
        role: response.customer.role,
      });
      setMail({
        subject: "A message from Pink Aura Wellness",
        body: `Hello ${response.customer.full_name},\n\n`,
      });
    } catch (caught) {
      setActionError(
        caught instanceof ApiError
          ? caught.message
          : "Could not load this customer.",
      );
    } finally {
      setDetailLoading(false);
    }
  }

  async function saveProfile() {
    if (!detail) {
      return;
    }

    setSaving(true);
    setActionError("");

    try {
      const response = await authorizedRequest<{ customer: AdminCustomerDetail }>(
        `/admin/customers/${detail.id}`,
        {
          method: "PATCH",
          body: {
            full_name: profile.full_name,
            email: profile.email,
            phone: profile.phone,
            ...(user?.id === detail.id
              ? {}
              : { status: profile.status, role: profile.role }),
          },
        },
      );
      setDetail(response.customer);
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError
          ? caught.message
          : "Could not save this customer.",
      );
    } finally {
      setSaving(false);
    }
  }

  async function sendEmail() {
    if (!detail) {
      return;
    }

    setMailing(true);
    setActionError("");
    setMailResult(null);

    try {
      const response = await authorizedRequest<EmailResult>(
        `/admin/customers/${detail.id}/email`,
        {
          method: "POST",
          body: { subject: mail.subject, body: mail.body },
        },
      );
      setMailResult(response.email);
    } catch (caught) {
      setActionError(
        caught instanceof ApiError ? caught.message : "Could not send this email.",
      );
    } finally {
      setMailing(false);
    }
  }

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <p className="text-[11px] text-muted-foreground">
          {data?.total ?? 0} customer accounts
        </p>
        <AdminSearch
          value={search}
          onChange={setSearch}
          onSubmit={() => setQuery(search.trim())}
          placeholder="Name, email or phone..."
        />
      </div>

      {actionError && !detail ? <AdminError message={actionError} /> : null}
      {error ? <AdminError message={error} onRetry={reload} /> : null}

      <AdminPanelCard
        title="Customers & staff"
        description="Open a full profile, edit contact details, change a role and send an email."
      >
        {loading && customers.length === 0 ? (
          <AdminLoading label="Loading customers..." />
        ) : customers.length === 0 ? (
          <p className="rounded-xl bg-sand/40 px-4 py-8 text-center text-[11.5px] text-muted-foreground">
            No customers match this search.
          </p>
        ) : (
          <AdminTable
            headings={[
              "Customer",
              "Phone",
              "Orders",
              "Lifetime value",
              "Last order",
              "Role",
              "Status",
              "Profile",
            ]}
          >
            {customers.map((customer) => (
              <tr key={customer.id} className="bg-card">
                <td className="px-3 py-2.5">
                  <span className="block text-[11.5px] font-semibold text-forest-deep">
                    {customer.full_name}
                  </span>
                  <span className="block text-[10px] text-muted-foreground">
                    {customer.email ?? "No email"}
                  </span>
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[11px] text-muted-foreground">
                  {customer.phone ?? "—"}
                </td>
                <td className="px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                  {customer.order_count}
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                  <Money paisa={customer.total_spent} />
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[10.5px] text-muted-foreground">
                  {customer.last_order_at
                    ? new Date(customer.last_order_at).toLocaleDateString("en-GB", {
                        day: "2-digit",
                        month: "short",
                        year: "numeric",
                      })
                    : "No orders"}
                </td>
                <td className="px-3 py-2.5">
                  <span className="rounded-full bg-forest/8 px-2 py-0.5 text-[9px] font-bold uppercase tracking-[0.08em] text-forest">
                    {(customer.role ?? "customer").replaceAll("_", " ")}
                  </span>
                </td>
                <td className="px-3 py-2.5">
                  <span className="rounded-full bg-forest/8 px-2 py-0.5 text-[9px] font-bold uppercase tracking-[0.08em] text-forest">
                    {customer.status}
                  </span>
                </td>
                <td className="px-3 py-2.5">
                  <button
                    type="button"
                    onClick={() => void openCustomer(customer)}
                    className="rounded-full bg-forest px-2.5 py-1 text-[9.5px] font-semibold text-cream hover:bg-forest-deep"
                  >
                    View
                  </button>
                </td>
              </tr>
            ))}
          </AdminTable>
        )}
      </AdminPanelCard>

      {detail || detailLoading ? (
        <div className="fixed inset-0 z-[70] flex items-end justify-center bg-forest-deep/55 p-0 backdrop-blur-sm sm:items-center sm:p-6">
          <div className="max-h-[92dvh] w-full max-w-3xl overflow-y-auto rounded-t-[2rem] bg-background shadow-2xl sm:rounded-[2rem]">
            <div className="sticky top-0 z-10 flex items-center justify-between gap-3 border-b border-border/70 bg-background/95 px-5 py-4 backdrop-blur">
              <div>
                <p className="text-[9.5px] font-bold uppercase tracking-[0.18em] text-clay">
                  Customer profile
                </p>
                <h2 className="font-display text-xl font-semibold text-forest-deep">
                  {detail?.full_name ?? "Loading..."}
                </h2>
              </div>
              <button
                type="button"
                onClick={() => setDetail(null)}
                className="flex size-8 items-center justify-center rounded-full border border-border/70 text-muted-foreground hover:text-forest"
                aria-label="Close customer profile"
              >
                <X className="size-4" />
              </button>
            </div>

            {detailLoading && !detail ? (
              <div className="p-6">
                <AdminLoading label="Loading customer..." />
              </div>
            ) : detail ? (
              <div className="space-y-4 p-5">
                {actionError ? <AdminError message={actionError} /> : null}

                <div className="grid grid-cols-2 gap-2 sm:grid-cols-4">
                  {[
                    ["Orders", detail.order_count],
                    ["Lifetime", <Money key="spent" paisa={detail.total_spent} />],
                    ["Reviews", detail.review_count],
                    ["Joined", new Date(detail.created_at).toLocaleDateString("en-GB")],
                  ].map(([label, value]) => (
                    <div
                      key={String(label)}
                      className="rounded-xl border border-border/70 bg-card px-3 py-2.5"
                    >
                      <p className="text-[9px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                        {label}
                      </p>
                      <p className="mt-1 text-[12px] font-semibold text-forest-deep">
                        {value}
                      </p>
                    </div>
                  ))}
                </div>

                <AdminPanelCard title="Profile" description="Edit contact and access details.">
                  <div className="grid gap-2 sm:grid-cols-2">
                    <label className="block">
                      <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                        Full name
                      </span>
                      <input
                        value={profile.full_name}
                        onChange={(event) =>
                          setProfile({ ...profile, full_name: event.target.value })
                        }
                        className={inputClass}
                      />
                    </label>
                    <label className="block">
                      <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                        Email
                      </span>
                      <input
                        value={profile.email}
                        onChange={(event) =>
                          setProfile({ ...profile, email: event.target.value })
                        }
                        className={inputClass}
                      />
                    </label>
                    <label className="block">
                      <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                        Phone
                      </span>
                      <input
                        value={profile.phone}
                        onChange={(event) =>
                          setProfile({ ...profile, phone: event.target.value })
                        }
                        className={inputClass}
                      />
                    </label>
                    <label className="block">
                      <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                        Status
                      </span>
                      <select
                        value={profile.status}
                        disabled={user?.id === detail.id}
                        onChange={(event) =>
                          setProfile({ ...profile, status: event.target.value })
                        }
                        className={cn(inputClass, "disabled:opacity-50")}
                      >
                        <option value="active">active</option>
                        <option value="disabled">disabled</option>
                      </select>
                    </label>
                    <label className="block">
                      <span className="mb-1 block text-[9.5px] font-bold uppercase tracking-[0.1em] text-muted-foreground">
                        Role
                      </span>
                      <select
                        value={profile.role}
                        disabled={user?.id === detail.id}
                        onChange={(event) =>
                          setProfile({ ...profile, role: event.target.value })
                        }
                        className={cn(inputClass, "disabled:opacity-50")}
                      >
                        <option value="customer">customer</option>
                        <option value="support">support</option>
                        <option value="catalog_manager">catalog_manager</option>
                        <option value="admin">admin</option>
                        <option value="super_admin">super_admin</option>
                      </select>
                    </label>
                  </div>
                  <button
                    type="button"
                    onClick={() => void saveProfile()}
                    disabled={saving}
                    className="mt-3 inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-60"
                  >
                    {saving ? <Loader2 className="size-3.5 animate-spin" /> : null}
                    Save profile
                  </button>
                </AdminPanelCard>

                <AdminPanelCard title="Send email" description="One-click email to this customer.">
                  <div className="grid gap-2">
                    <input
                      value={mail.subject}
                      onChange={(event) => setMail({ ...mail, subject: event.target.value })}
                      placeholder="Subject"
                      className={inputClass}
                    />
                    <textarea
                      value={mail.body}
                      onChange={(event) => setMail({ ...mail, body: event.target.value })}
                      placeholder="Message"
                      className={cn(inputClass, "h-28 resize-y py-2")}
                    />
                  </div>
                  <div className="mt-2 flex flex-wrap items-center gap-2">
                    <button
                      type="button"
                      onClick={() => void sendEmail()}
                      disabled={mailing || !detail.email}
                      className="inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream disabled:opacity-50"
                    >
                      {mailing ? (
                        <Loader2 className="size-3.5 animate-spin" />
                      ) : (
                        <Mail className="size-3.5" />
                      )}
                      Send email
                    </button>
                    {!detail.email ? (
                      <span className="text-[10px] text-clay">
                        This customer has no email address.
                      </span>
                    ) : null}
                  </div>
                  {mailResult ? (
                    <p
                      className={cn(
                        "mt-2 rounded-xl px-3 py-2 text-[10.5px]",
                        mailResult.sent
                          ? "bg-forest/8 text-forest"
                          : "bg-gold/15 text-forest-deep",
                      )}
                    >
                      {mailResult.message}
                    </p>
                  ) : null}
                </AdminPanelCard>

                <AdminPanelCard title="Addresses" description={`${detail.addresses.length} saved`}>
                  {detail.addresses.length === 0 ? (
                    <p className="text-[11px] text-muted-foreground">No saved addresses.</p>
                  ) : (
                    <div className="grid gap-2 sm:grid-cols-2">
                      {detail.addresses.map((address) => (
                        <div
                          key={address.id}
                          className="rounded-xl border border-border/70 bg-card p-3 text-[10.5px] leading-5"
                        >
                          <p className="font-semibold text-forest-deep">
                            {address.label} · {address.recipient}
                          </p>
                          <p className="text-muted-foreground">
                            {address.address_line}, {address.thana}, {address.district},{" "}
                            {address.division}
                          </p>
                          <p className="text-muted-foreground">{address.phone}</p>
                        </div>
                      ))}
                    </div>
                  )}
                </AdminPanelCard>

                <AdminPanelCard title="Order history" description={`${detail.orders.length} recent`}>
                  {detail.orders.length === 0 ? (
                    <p className="text-[11px] text-muted-foreground">No orders yet.</p>
                  ) : (
                    <AdminTable headings={["Order", "Status", "Total", "Placed"]}>
                      {detail.orders.map((order) => (
                        <tr key={order.id} className="bg-card">
                          <td className="px-3 py-2 text-[10.5px] font-semibold text-forest-deep">
                            {order.order_number}
                          </td>
                          <td className="px-3 py-2">
                            <StatusBadge status={order.status} />
                          </td>
                          <td className="px-3 py-2 text-[10.5px] text-muted-foreground">
                            <Money paisa={order.total} />
                          </td>
                          <td className="px-3 py-2 text-[10px] text-muted-foreground">
                            {new Date(order.placed_at).toLocaleDateString("en-GB")}
                          </td>
                        </tr>
                      ))}
                    </AdminTable>
                  )}
                </AdminPanelCard>

                <AdminPanelCard title="Reviews" description={`${detail.reviews.length} total`}>
                  {detail.reviews.length === 0 ? (
                    <p className="text-[11px] text-muted-foreground">No reviews yet.</p>
                  ) : (
                    <div className="space-y-2">
                      {detail.reviews.map((review) => (
                        <div
                          key={review.id}
                          className="rounded-xl border border-border/70 bg-card p-3"
                        >
                          <div className="flex items-center justify-between gap-2">
                            <p className="text-[10.5px] font-semibold text-forest-deep">
                              {review.product_name} · {review.rating}/5
                            </p>
                            <StatusBadge status={review.status} />
                          </div>
                          <p className="mt-1 text-[10.5px] leading-5 text-muted-foreground">
                            {review.body}
                          </p>
                        </div>
                      ))}
                    </div>
                  )}
                </AdminPanelCard>
              </div>
            ) : null}
          </div>
        </div>
      ) : null}
    </div>
  );
}
