"use client";

import {
  ArrowLeft,
  Bell,
  Boxes,
  ChevronDown,
  FileText,
  LayoutDashboard,
  LogOut,
  Menu,
  Package,
  ShieldAlert,
  ShieldCheck,
  ShoppingBag,
  Star,
  Tags,
  Ticket,
  Users,
} from "lucide-react";
import { useState } from "react";

import { AdminCategories } from "@/components/admin/admin-categories";
import { AdminCoupons } from "@/components/admin/admin-coupons";
import { AdminContentManager } from "@/components/admin/admin-content";
import { AdminCustomers } from "@/components/admin/admin-customers";
import { AdminInventory } from "@/components/admin/admin-inventory";
import { AdminOrders } from "@/components/admin/admin-orders";
import { AdminOverview } from "@/components/admin/admin-overview";
import { AdminProducts } from "@/components/admin/admin-products";
import { AdminReviews } from "@/components/admin/admin-reviews";
import { useAdminData, type AdminSectionId } from "@/components/admin/admin-ui";
import { LoginForm } from "@/components/auth/login-form";
import { BrandMark } from "@/components/brand-logo";
import { Badge } from "@/components/ui/badge";
import { Button, buttonVariants } from "@/components/ui/button";
import { Card, CardContent } from "@/components/ui/card";
import {
  DropdownMenu,
  DropdownMenuContent,
  DropdownMenuItem,
  DropdownMenuSeparator,
  DropdownMenuTrigger,
} from "@/components/ui/dropdown-menu";
import { Separator } from "@/components/ui/separator";
import {
  Sheet,
  SheetContent,
  SheetHeader,
  SheetTitle,
} from "@/components/ui/sheet";
import { Link, useRouter } from "@/i18n/navigation";
import type { AdminDashboard, ApiUser } from "@/lib/api";
import { logout, useAuth } from "@/lib/auth-store";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const staffRoles: ApiUser["role"][] = [
  "support",
  "catalog_manager",
  "admin",
  "super_admin",
];

const sections: Array<{
  id: AdminSectionId;
  label: string;
  description: string;
  icon: typeof LayoutDashboard;
}> = [
  {
    id: "overview",
    label: "Overview",
    description: "Store health, recent orders and items that need attention.",
    icon: LayoutDashboard,
  },
  {
    id: "orders",
    label: "Orders",
    description: "Process orders, update status and print invoices or labels.",
    icon: Package,
  },
  {
    id: "products",
    label: "Products",
    description: "Create and manage products, variants and product photos.",
    icon: ShoppingBag,
  },
  {
    id: "categories",
    label: "Categories",
    description: "Organise the storefront taxonomy and category imagery.",
    icon: Tags,
  },
  {
    id: "inventory",
    label: "Inventory",
    description: "Receive stock, track batches and adjust quantities.",
    icon: Boxes,
  },
  {
    id: "customers",
    label: "Customers",
    description: "Review customer and staff accounts, roles and order history.",
    icon: Users,
  },
  {
    id: "reviews",
    label: "Reviews",
    description: "Moderate product reviews and publish staff replies.",
    icon: Star,
  },
  {
    id: "coupons",
    label: "Coupons",
    description: "Create discount codes and manage campaign offers.",
    icon: Ticket,
  },
  {
    id: "content",
    label: "Content",
    description: "Edit homepage copy, banners and information pages.",
    icon: FileText,
  },
];

const roleLabels: Record<string, string> = {
  support: "Support",
  catalog_manager: "Catalog manager",
  admin: "Administrator",
  super_admin: "Super administrator",
};

function isStaff(user: ApiUser | null) {
  return Boolean(user && staffRoles.includes(user.role));
}

export function AdminPanel() {
  const { status, user } = useAuth();

  if (status === "loading") {
    return (
      <div className={cn(container, "flex min-h-[55vh] items-center justify-center")}>
        <span className="flex items-center gap-2 text-[12px] font-medium text-muted-foreground">
          <span className="size-4 animate-spin rounded-full border-2 border-forest/20 border-t-forest" />
          Checking admin access...
        </span>
      </div>
    );
  }

  if (status === "guest") {
    return (
      <div className={cn(container, "py-10 sm:py-16")}>
        <Card className="mx-auto max-w-md border-border/70 shadow-sm">
          <CardContent className="p-6 sm:p-8">
            <div className="flex items-center gap-3">
              <BrandMark className="size-11" />
              <div>
                <p className="text-[9px] font-bold uppercase tracking-[0.18em] text-clay">
                  Pink Aura Wellness
                </p>
                <p className="font-display text-lg font-semibold text-forest-deep">
                  Admin workspace
                </p>
              </div>
            </div>
            <h1 className="mt-6 font-display text-3xl font-semibold text-forest-deep">
              Staff sign in
            </h1>
            <p className="mt-2 text-[12.5px] leading-6 text-muted-foreground">
              Use an account with admin, support or catalog-manager access.
              Customer accounts cannot open this panel.
            </p>
            <div className="mt-6">
              <LoginForm redirectTo="/admin" />
            </div>
          </CardContent>
        </Card>

        <Link
          href="/"
          className="mx-auto mt-4 flex w-fit items-center justify-center gap-1.5 text-[11px] font-semibold text-forest/60 transition-colors hover:text-forest"
        >
          <ArrowLeft className="size-3.5" />
          Back to the store
        </Link>
      </div>
    );
  }

  if (!user || !isStaff(user)) {
    return (
      <div className={cn(container, "py-14 sm:py-20")}>
        <Card className="mx-auto max-w-md border-clay/20 text-center shadow-sm">
          <CardContent className="p-6 sm:p-8">
            <span className="mx-auto flex size-12 items-center justify-center rounded-full bg-clay/10 text-clay">
              <ShieldAlert className="size-5" />
            </span>
            <h1 className="mt-4 font-display text-2xl font-semibold text-forest-deep">
              No admin access
            </h1>
            <p className="mt-2 text-[12px] leading-6 text-muted-foreground">
              You are signed in as{" "}
              <span className="font-semibold text-forest-deep">
                {user?.full_name ?? "a customer"}
              </span>{" "}
              ({user?.role ?? "customer"}). Only staff accounts can open the
              admin panel.
            </p>
            <div className="mt-5 flex flex-col gap-2">
              <Button
                type="button"
                className="h-10 w-full rounded-full"
                onClick={() => void logout()}
              >
                Switch account
              </Button>
              <Link
                href="/account"
                className={buttonVariants({
                  variant: "outline",
                  className: "h-10 w-full rounded-full",
                })}
              >
                Back to my account
              </Link>
            </div>
          </CardContent>
        </Card>
      </div>
    );
  }

  return <AdminWorkspace user={user} />;
}

function AdminWorkspace({ user }: { user: ApiUser }) {
  const router = useRouter();
  const [section, setSection] = useState<AdminSectionId>("overview");
  const [loggingOut, setLoggingOut] = useState(false);
  const [navOpen, setNavOpen] = useState(false);
  const dashboard = useAdminData<{ dashboard: AdminDashboard }>(
    "/admin/dashboard",
  );
  const activeSection = sections.find((item) => item.id === section) ?? sections[0];
  const initial = user.full_name.trim().charAt(0) || "A";
  const stats = dashboard.data?.dashboard;

  const notifications: Array<{
    id: string;
    title: string;
    description: string;
    section: AdminSectionId;
    tone: string;
  }> = [];

  if (stats) {
    if (stats.pending_orders > 0) {
      notifications.push({
        id: "pending-orders",
        title: `${stats.pending_orders} pending order${stats.pending_orders === 1 ? "" : "s"}`,
        description: "Wait for confirmation",
        section: "orders",
        tone: "bg-clay",
      });
    }
    if (stats.pending_reviews > 0) {
      notifications.push({
        id: "pending-reviews",
        title: `${stats.pending_reviews} review${stats.pending_reviews === 1 ? "" : "s"} to moderate`,
        description: "Approve, hide or reply",
        section: "reviews",
        tone: "bg-gold",
      });
    }
    if (stats.low_stock_variants > 0) {
      notifications.push({
        id: "low-stock",
        title: `${stats.low_stock_variants} low-stock variant${stats.low_stock_variants === 1 ? "" : "s"}`,
        description: "Restock before dispatch",
        section: "inventory",
        tone: "bg-forest",
      });
    }
  }

  async function handleLogout() {
    setLoggingOut(true);

    try {
      await logout();
    } finally {
      setLoggingOut(false);
    }
  }

  function goToSection(next: AdminSectionId) {
    setSection(next);
    setNavOpen(false);
  }

  const navigation = (
    <nav aria-label="Admin sections" className="grid gap-1">
      {sections.map((item) => {
        const active = item.id === section;

        return (
          <Button
            key={item.id}
            type="button"
            variant={active ? "default" : "ghost"}
            aria-current={active ? "page" : undefined}
            onClick={() => goToSection(item.id)}
            className={cn(
              "h-10 w-full justify-start gap-2.5 rounded-xl px-3 text-[12px] font-semibold",
              active
                ? "bg-forest text-cream shadow-sm hover:bg-forest-deep"
                : "text-forest/65 hover:bg-forest/5 hover:text-forest",
            )}
          >
            <item.icon className="size-4 shrink-0" strokeWidth={1.9} />
            <span className="truncate">{item.label}</span>
            {active ? <span className="ml-auto size-1.5 rounded-full bg-gold" /> : null}
          </Button>
        );
      })}
    </nav>
  );

  const sidebarContent = (
    <div className="flex h-full min-h-0 flex-col bg-card">
      <div className="flex items-center gap-3 border-b border-border/70 px-4 py-4">
        <BrandMark className="size-9" />
        <div className="min-w-0">
          <p className="truncate font-display text-base font-semibold text-forest-deep">
            Pink Aura
          </p>
          <p className="text-[8px] font-bold uppercase tracking-[0.18em] text-clay">
            Admin workspace
          </p>
        </div>
      </div>

      <div className="min-h-0 flex-1 overflow-y-auto px-3 py-4">
        <p className="px-2 pb-2 text-[8.5px] font-bold uppercase tracking-[0.18em] text-muted-foreground">
          Store operations
        </p>
        {navigation}

        <Separator className="my-4" />

        <div className="rounded-2xl border border-border/70 bg-sand/40 p-3">
          <div className="flex items-center gap-2.5">
            <span className="flex size-8 shrink-0 items-center justify-center rounded-full bg-forest font-display text-sm font-semibold text-cream">
              {initial}
            </span>
            <div className="min-w-0">
              <p className="truncate text-[11.5px] font-semibold text-forest-deep">
                {user.full_name}
              </p>
              <p className="truncate text-[9.5px] text-muted-foreground">
                {user.email ?? user.phone}
              </p>
            </div>
          </div>
          <Badge
            variant="outline"
            className="mt-2 border-forest/15 bg-card text-[8px] uppercase tracking-[0.08em] text-forest/70"
          >
            {roleLabels[user.role] ?? user.role}
          </Badge>
        </div>
      </div>

      <div className="border-t border-border/70 p-3">
        <div className="grid grid-cols-2 gap-2">
          <Link
            href="/"
            className={buttonVariants({
              variant: "outline",
              size: "sm",
              className: "h-9 justify-center rounded-xl",
            })}
          >
            Store
          </Link>
          <Button
            type="button"
            variant="ghost"
            size="sm"
            onClick={() => void handleLogout()}
            disabled={loggingOut}
            className="h-9 justify-center rounded-xl text-muted-foreground hover:text-clay"
          >
            <LogOut className="size-3.5" />
            {loggingOut ? "..." : "Sign out"}
          </Button>
        </div>
      </div>
    </div>
  );

  return (
    <div className={cn(container, "py-3 sm:py-5")}>
      <div className="sticky top-0 z-40 -mx-4 mb-4 flex items-center justify-between gap-3 border-b border-border/70 bg-background/90 px-4 py-2.5 backdrop-blur sm:-mx-6 sm:px-6 lg:mx-0 lg:rounded-2xl lg:border lg:bg-card lg:px-4 lg:shadow-xs">
        <div className="flex min-w-0 items-center gap-2.5">
          <Button
            type="button"
            variant="outline"
            size="icon-sm"
            onClick={() => setNavOpen(true)}
            aria-label="Open admin navigation"
            className="shrink-0 rounded-full lg:hidden"
          >
            <Menu className="size-3.5" />
          </Button>
          <div className="min-w-0">
            <p className="text-[8px] font-bold uppercase tracking-[0.18em] text-clay">
              Pink Aura Wellness admin
            </p>
            <h1 className="truncate font-display text-[16px] font-semibold leading-tight text-forest-deep">
              {activeSection.label}
            </h1>
          </div>
        </div>

        <div className="flex shrink-0 items-center gap-1.5">
          <DropdownMenu>
            <DropdownMenuTrigger
              aria-label="Notifications"
              className="relative flex size-9 items-center justify-center rounded-full border border-border/70 bg-card text-forest shadow-xs outline-none transition-colors hover:border-forest/30 hover:bg-forest/5"
            >
              <Bell className="size-4" strokeWidth={1.8} />
              {notifications.length > 0 ? (
                <span className="absolute -right-1 -top-1 flex min-w-4 items-center justify-center rounded-full bg-clay px-1 text-[8px] font-bold leading-4 text-cream">
                  {notifications.length}
                </span>
              ) : null}
            </DropdownMenuTrigger>
            <DropdownMenuContent align="end" className="w-[19rem] max-w-[calc(100vw-2rem)] p-1.5">
              <div className="flex items-center justify-between px-2 py-1.5 text-xs font-medium text-muted-foreground">
                <span>Notifications</span>
                <Badge variant="outline" className="h-5 border-forest/15 px-2 text-[8px] text-forest/70">
                  {notifications.length}
                </Badge>
              </div>
              <DropdownMenuSeparator />
              {dashboard.loading && notifications.length === 0 ? (
                <div className="px-2 py-4 text-center text-[11px] text-muted-foreground">
                  Checking notifications...
                </div>
              ) : notifications.length === 0 ? (
                <div className="px-2 py-5 text-center">
                  <p className="text-[11.5px] font-semibold text-forest-deep">All caught up</p>
                  <p className="mt-0.5 text-[10px] text-muted-foreground">
                    No pending orders, reviews or low-stock items.
                  </p>
                </div>
              ) : (
                notifications.map((notification) => (
                  <DropdownMenuItem
                    key={notification.id}
                    onClick={() => goToSection(notification.section)}
                    className="items-start gap-2 px-2 py-2"
                  >
                    <span className={cn("mt-1.5 size-2 shrink-0 rounded-full", notification.tone)} />
                    <span className="min-w-0">
                      <span className="block text-[11.5px] font-semibold text-forest-deep">
                        {notification.title}
                      </span>
                      <span className="block text-[10px] text-muted-foreground">
                        {notification.description}
                      </span>
                    </span>
                  </DropdownMenuItem>
                ))
              )}
            </DropdownMenuContent>
          </DropdownMenu>

          <DropdownMenu>
            <DropdownMenuTrigger
              aria-label="Open profile menu"
              className="flex h-9 items-center gap-1.5 rounded-full border border-border/70 bg-card pl-1 pr-2 text-forest shadow-xs outline-none transition-colors hover:border-forest/30 hover:bg-forest/5"
            >
              <span className="flex size-7 items-center justify-center rounded-full bg-forest font-display text-[11px] font-semibold text-cream">
                {initial}
              </span>
              <span className="hidden text-left sm:block">
                <span className="block text-[10px] font-semibold leading-3 text-forest-deep">
                  {user.full_name.split(" ")[0]}
                </span>
                <span className="mt-0.5 block text-[7.5px] font-bold uppercase tracking-[0.08em] text-muted-foreground">
                  {roleLabels[user.role] ?? user.role}
                </span>
              </span>
              <ChevronDown className="hidden size-3 text-muted-foreground sm:block" />
            </DropdownMenuTrigger>
            <DropdownMenuContent align="end" className="w-64">
              <div className="flex items-center gap-3 p-2.5">
                <span className="flex size-10 shrink-0 items-center justify-center rounded-full bg-forest font-display text-sm font-semibold text-cream">
                  {initial}
                </span>
                <div className="min-w-0">
                  <p className="truncate text-[11.5px] font-semibold text-forest-deep">
                    {user.full_name}
                  </p>
                  <p className="truncate text-[9.5px] text-muted-foreground">
                    {user.email ?? user.phone}
                  </p>
                  <Badge
                    variant="outline"
                    className="mt-1 border-forest/15 px-1.5 py-0 text-[7.5px] uppercase tracking-[0.08em] text-forest/70"
                  >
                    {roleLabels[user.role] ?? user.role}
                  </Badge>
                </div>
              </div>
              <DropdownMenuSeparator />
              <DropdownMenuItem onClick={() => router.push("/account")}>
                My account
              </DropdownMenuItem>
              <DropdownMenuItem onClick={() => router.push("/")}>
                View store
              </DropdownMenuItem>
              <DropdownMenuSeparator />
              <DropdownMenuItem
                variant="destructive"
                onClick={() => void handleLogout()}
                disabled={loggingOut}
              >
                <LogOut className="size-3.5" />
                {loggingOut ? "Signing out..." : "Sign out"}
              </DropdownMenuItem>
            </DropdownMenuContent>
          </DropdownMenu>
        </div>
      </div>

      <div className="mb-4 flex flex-wrap items-end justify-between gap-3">
        <div>
          <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-clay">
            <span className="h-px w-5 bg-clay/60" />
            Pink Aura Wellness admin
          </p>
          <h2 className="mt-1 font-display text-[1.6rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-[1.9rem]">
            Store control room
          </h2>
          <p className="mt-1 text-[11.5px] text-muted-foreground">
            {user.full_name} · {user.email ?? user.phone} ·{" "}
            {roleLabels[user.role] ?? user.role}
          </p>
        </div>
        <Badge
          variant="outline"
          className="hidden border-forest/15 bg-card text-[9px] uppercase tracking-[0.08em] text-forest/70 sm:inline-flex"
        >
          <ShieldCheck className="size-3 text-forest" />
          Staff access
        </Badge>
      </div>

      <div className="grid gap-4 lg:grid-cols-[236px_minmax(0,1fr)] lg:items-start lg:gap-6">
        <aside className="sticky top-20 hidden h-[calc(100vh-6rem)] overflow-hidden rounded-[1.5rem] border border-border/70 shadow-xs lg:block">
          {sidebarContent}
        </aside>

        <Sheet open={navOpen} onOpenChange={setNavOpen}>
          <SheetContent
            side="left"
            className="w-[19rem] max-w-[86vw] gap-0 border-r border-border/70 bg-card p-0"
          >
            <SheetHeader className="sr-only">
              <SheetTitle>Admin navigation</SheetTitle>
            </SheetHeader>
            {sidebarContent}
          </SheetContent>
        </Sheet>

        <div className="min-w-0">
          <p className="mb-3 text-[11px] text-muted-foreground">
            {activeSection.description}
          </p>
          {section === "overview" ? (
            <AdminOverview onNavigate={goToSection} />
          ) : section === "orders" ? (
            <AdminOrders />
          ) : section === "products" ? (
            <AdminProducts />
          ) : section === "categories" ? (
            <AdminCategories />
          ) : section === "inventory" ? (
            <AdminInventory />
          ) : section === "customers" ? (
            <AdminCustomers />
          ) : section === "reviews" ? (
            <AdminReviews />
          ) : section === "coupons" ? (
            <AdminCoupons />
          ) : (
            <AdminContentManager />
          )}
        </div>
      </div>
    </div>
  );
}
