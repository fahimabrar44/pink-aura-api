"use server";

import { updateTag } from "next/cache";

export async function revalidateStoreCatalog() {
  updateTag("store-categories");
  updateTag("store-products");
}
