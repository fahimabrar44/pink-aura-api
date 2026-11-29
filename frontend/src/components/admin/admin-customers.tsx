"use client";

import { useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminSearch,
  AdminTable,
  Money,
  useAdminData,
} from "@/components/admin/admin-ui";
import type { AdminCustomer, PaginatedResponse } from "@/lib/api";

export function AdminCustomers() {
  const [search, setSearch] = useState("");
  const [query, setQuery] = useState("");

  const params = new URLSearchParams({ limit: "100" });

  if (query) {
    params.set("q", query);
  }

  const { data, loading, error, reload } = useAdminData<
    PaginatedResponse<"customers", AdminCustomer>
  >(`/admin/customers?${params.toString()}`);

  const customers = data?.customers ?? [];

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

      {error ? <AdminError message={error} onRetry={reload} /> : null}

      <AdminPanelCard
        title="Customers"
        description="Customer accounts, order activity and lifetime value."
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
              "Joined",
              "Status",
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
                    ? new Date(customer.last_order_at).toLocaleDateString(
                        "en-GB",
                        { day: "2-digit", month: "short", year: "numeric" },
                      )
                    : "No orders"}
                </td>
                <td className="whitespace-nowrap px-3 py-2.5 text-[10.5px] text-muted-foreground">
                  {new Date(customer.created_at).toLocaleDateString("en-GB", {
                    day: "2-digit",
                    month: "short",
                    year: "numeric",
                  })}
                </td>
                <td className="px-3 py-2.5">
                  <span className="rounded-full bg-forest/8 px-2 py-0.5 text-[9px] font-bold uppercase tracking-[0.08em] text-forest">
                    {customer.status}
                  </span>
                </td>
              </tr>
            ))}
          </AdminTable>
        )}
      </AdminPanelCard>
    </div>
  );
}
