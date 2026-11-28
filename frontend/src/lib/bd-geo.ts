export const divisions = [
  { value: "Dhaka", label: { bn: "ঢাকা", en: "Dhaka" } },
  { value: "Chattogram", label: { bn: "চট্টগ্রাম", en: "Chattogram" } },
  { value: "Rajshahi", label: { bn: "রাজশাহী", en: "Rajshahi" } },
  { value: "Khulna", label: { bn: "খুলনা", en: "Khulna" } },
  { value: "Barishal", label: { bn: "বরিশাল", en: "Barishal" } },
  { value: "Sylhet", label: { bn: "সিলেট", en: "Sylhet" } },
  { value: "Rangpur", label: { bn: "রংপুর", en: "Rangpur" } },
  { value: "Mymensingh", label: { bn: "ময়মনসিংহ", en: "Mymensingh" } },
] as const;

export type Division = (typeof divisions)[number]["value"];
