/**
 * Demo catalogue used by the Phase 0 storefront.
 * Replace with API-backed data once `/api/v1/products` is live.
 */

export type Locale = "bn" | "en";
export type Localized = Record<Locale, string>;

export type CategorySlug = "supplements" | "skincare" | "haircare" | "wellness";
export type ProductTone = "sage" | "rose" | "amber" | "sky" | "lavender";
export type ProductKind = "bottle" | "jar" | "tube" | "pouch" | "dropper";
export type ProductBadge = "bestseller" | "new";

export type Category = {
  slug: string;
  name: Localized;
  description: Localized;
  icon: "supplements" | "skincare" | "haircare" | "wellness";
  gradient: string;
  productCount?: number;
};

export type ProductVariant = {
  id: string;
  name: string;
  sku: string;
  price: number;
  compareAtPrice?: number;
  stockAvailable: number;
  inStock: boolean;
};

export type Product = {
  slug: string;
  category: string;
  categoryName?: Localized;
  name: Localized;
  shortDescription: Localized;
  description: Localized;
  size: Localized;
  packLabel: string;
  imageUrl?: string;
  price: number;
  compareAtPrice?: number;
  rating: number;
  reviewCount: number;
  highlights: Record<Locale, string[]>;
  badge?: ProductBadge;
  tone: ProductTone;
  kind: ProductKind;
  featured: boolean;
  variants?: ProductVariant[];
};

export const FREE_SHIPPING_THRESHOLD = 149_900;

export const categories: Category[] = [
  {
    slug: "supplements",
    name: { bn: "সাপ্লিমেন্ট", en: "Supplements" },
    description: {
      bn: "ভিটামিন, মিনারেল ও দৈনন্দিন পুষ্টি",
      en: "Vitamins, minerals and daily nutrition",
    },
    icon: "supplements",
    gradient: "from-[#f6d4df] to-[#fdf0f4]",
  },
  {
    slug: "skincare",
    name: { bn: "স্কিনকেয়ার", en: "Skincare" },
    description: {
      bn: "সিরাম, ক্লিনজার ও গ্লো-বুস্টিং যত্ন",
      en: "Serums, cleansers and glow-boosting care",
    },
    icon: "skincare",
    gradient: "from-[#f3d3dc] to-[#fceef2]",
  },
  {
    slug: "haircare",
    name: { bn: "হেয়ারকেয়ার", en: "Haircare" },
    description: {
      bn: "চুলের বৃদ্ধি ও খুশকিমুক্ত যত্ন",
      en: "Growth support and flake-free care",
    },
    icon: "haircare",
    gradient: "from-[#f0d9d0] to-[#fbf1ec]",
  },
  {
    slug: "wellness",
    name: { bn: "ওয়েলনেস", en: "Wellness" },
    description: {
      bn: "ঘুম, স্ট্রেস ও সামগ্রিক সুস্থতা",
      en: "Sleep, stress and whole-body wellbeing",
    },
    icon: "wellness",
    gradient: "from-[#eed9e4] to-[#fbf0f5]",
  },
];

export const products: Product[] = [
  {
    slug: "vitamin-d3-k2",
    category: "supplements",
    name: { bn: "ভিটামিন ডি৩ + কে২", en: "Vitamin D3 + K2" },
    shortDescription: {
      bn: "হাড় ও ইমিউন সাপোর্টের জন্য দৈনিক ডোজ",
      en: "Daily support for bones and immunity",
    },
    description: {
      bn: "উচ্চ শোষণযোগ্য ভিটামিন ডি৩ (২০০০ IU) এবং ভিটামিন কে২ (MK-7)-এর সমন্বয়। হাড়ের স্বাস্থ্য, ইমিউন সিস্টেম এবং ক্যালসিয়ামের সঠিক ব্যবহারে সহায়তা করে। অলিভ অয়েল বেসে তৈরি, তাই সহজে শোষিত হয়।",
      en: "A considered blend of highly absorbable vitamin D3 (2000 IU) and vitamin K2 (MK-7). Supports bone health, immune function and proper calcium utilization. Suspended in olive oil for easy absorption.",
    },
    size: { bn: "৬০টি সফটজেল", en: "60 softgels" },
    packLabel: "VITAMIN D3 + K2",
    price: 125_000,
    compareAtPrice: 150_000,
    rating: 4.9,
    reviewCount: 214,
    highlights: {
      bn: [
        "হাড় ও দাঁতের সুস্থতায় সহায়ক",
        "ইমিউন সিস্টেম সাপোর্ট",
        "সহজ শোষণের জন্য অলিভ অয়েল বেস",
        "প্রতিদিন এক ক্যাপসুল",
      ],
      en: [
        "Supports bone and dental health",
        "Immune system support",
        "Olive oil base for easy absorption",
        "One softgel a day",
      ],
    },
    badge: "bestseller",
    tone: "amber",
    kind: "bottle",
    featured: true,
  },
  {
    slug: "omega-3-fish-oil",
    category: "supplements",
    name: { bn: "ওমেগা-৩ ফিশ অয়েল", en: "Omega-3 Fish Oil" },
    shortDescription: {
      bn: "হার্ট, ব্রেইন ও জয়েন্ট সাপোর্ট",
      en: "Heart, brain and joint support",
    },
    description: {
      bn: "প্রতিটি সফটজেলে ১০০০mg ফিশ অয়েল, যার মধ্যে ১৮০mg EPA ও ১২০mg DHA রয়েছে। হার্ট ও ব্রেইনের স্বাস্থ্য এবং জয়েন্টের আরামে সহায়তা করে। মার্কারি-টেস্টেড ও পিউরিফায়েড।",
      en: "1000mg of fish oil per softgel, delivering 180mg EPA and 120mg DHA. Supports heart and brain health and everyday joint comfort. Purified and mercury-tested.",
    },
    size: { bn: "৬০টি সফটজেল", en: "60 softgels" },
    packLabel: "OMEGA-3 1000",
    price: 145_000,
    rating: 4.8,
    reviewCount: 178,
    highlights: {
      bn: [
        "১৮০mg EPA ও ১২০mg DHA প্রতি ক্যাপসুলে",
        "হার্ট ও ব্রেইনের স্বাস্থ্য সাপোর্ট",
        "মার্কারি-টেস্টেড, পিউরিফায়েড অয়েল",
        "মাছের গন্ধ কমাতে এন্টারিক কোটিং",
      ],
      en: [
        "180mg EPA and 120mg DHA per softgel",
        "Supports heart and brain health",
        "Purified, mercury-tested oil",
        "Enteric coated to reduce fishy aftertaste",
      ],
    },
    tone: "sage",
    kind: "bottle",
    featured: true,
  },
  {
    slug: "magnesium-glycinate",
    category: "supplements",
    name: { bn: "ম্যাগনেসিয়াম গ্লাইসিনেট", en: "Magnesium Glycinate" },
    shortDescription: {
      bn: "শান্ত ঘুম ও পেশির বিশ্রামে সহায়ক",
      en: "Support for calmer sleep and rested muscles",
    },
    description: {
      bn: "উচ্চ বায়োঅ্যাভেইলেবিলিটির ম্যাগনেসিয়াম গ্লাইসিনেট, প্রতি সার্ভিংয়ে ৪০০mg। পেশির বিশ্রাম, স্নায়বিক স্বাভাবিক কার্যক্রম এবং শান্ত ঘুমে সহায়তা করে। পেটের জন্য কোমল ফর্ম।",
      en: "Highly bioavailable magnesium glycinate, 400mg per serving. Supports muscle recovery, normal nervous system function and calmer sleep. A gentle form for sensitive stomachs.",
    },
    size: { bn: "৯০টি ক্যাপসুল", en: "90 capsules" },
    packLabel: "MAGNESIUM",
    price: 99_000,
    rating: 4.7,
    reviewCount: 96,
    highlights: {
      bn: [
        "প্রতি সার্ভিংয়ে ৪০০mg ম্যাগনেসিয়াম",
        "পেশি ও স্নায়ুর স্বাভাবিক কার্যক্রম",
        "ঘুমের রুটিনে সহায়ক",
        "পেটের জন্য কোমল গ্লাইসিনেট ফর্ম",
      ],
      en: [
        "400mg magnesium per serving",
        "Supports normal muscle and nerve function",
        "Fits into your evening wind-down routine",
        "Gentle glycinate form for sensitive stomachs",
      ],
    },
    badge: "new",
    tone: "sky",
    kind: "jar",
    featured: false,
  },
  {
    slug: "daily-multivitamin",
    category: "supplements",
    name: { bn: "ডেইলি মাল্টিভিটামিন", en: "Daily Multivitamin" },
    shortDescription: {
      bn: "প্রতিদিনের ২৩টি ভিটামিন ও মিনারেল",
      en: "23 essential vitamins and minerals, daily",
    },
    description: {
      bn: "ব্যস্ত দিনের ঘাটতি পূরণে ২৩টি ভিটামিন ও মিনারেলের ভারসাম্যপূর্ণ মিশ্রণ। ভিটামিন বি-কমপ্লেক্স, ভিটামিন সি, ডি, জিংক ও সেলেনিয়ামসহ দৈনিক এক ডোজে সম্পূর্ণ পুষ্টি সাপোর্ট।",
      en: "A balanced blend of 23 vitamins and minerals for busy days. With B-complex, vitamins C and D, zinc and selenium—one daily dose of comprehensive nutritional support.",
    },
    size: { bn: "৬০টি ট্যাবলেট", en: "60 tablets" },
    packLabel: "DAILY 23",
    price: 85_000,
    compareAtPrice: 99_000,
    rating: 4.8,
    reviewCount: 302,
    highlights: {
      bn: [
        "২৩টি প্রয়োজনীয় ভিটামিন ও মিনারেল",
        "ব্যস্ত দিনের পুষ্টি ঘাটতি পূরণে",
        "ভিটামিন বি-কমপ্লেক্স ও জিংক",
        "দৈনিক এক ট্যাবলেট",
      ],
      en: [
        "23 essential vitamins and minerals",
        "Helps fill nutritional gaps on busy days",
        "With B-complex and zinc",
        "Just one tablet a day",
      ],
    },
    badge: "bestseller",
    tone: "amber",
    kind: "jar",
    featured: true,
  },
  {
    slug: "hyaluronic-glow-serum",
    category: "skincare",
    name: { bn: "হায়ালুরোনিক গ্লো সিরাম", en: "Hyaluronic Glow Serum" },
    shortDescription: {
      bn: "২৪ ঘণ্টার হাইড্রেশন, নরম ও দীপ্তিময় ত্বক",
      en: "24-hour hydration for soft, luminous skin",
    },
    description: {
      bn: "তিনটি মলিক্যুলার ওয়েটের হায়ালুরোনিক অ্যাসিড ও প্রো-ভিটামিন বি৫-এর হালকা ফর্মুলা। ত্বকে দ্রুত শোষিত হয়ে দীর্ঘস্থায়ী আর্দ্রতা দেয়, রোমকূপ মসৃণ দেখায় এবং গ্লো বাড়ায়। সব ধরনের ত্বকের জন্য উপযোগী।",
      en: "A lightweight formula with three molecular weights of hyaluronic acid plus pro-vitamin B5. Absorbs quickly to deliver lasting hydration, visibly smooth texture and a healthy glow. Suitable for all skin types.",
    },
    size: { bn: "৩০ মিলি", en: "30 ml" },
    packLabel: "HYALURONIC GLOW",
    price: 115_000,
    compareAtPrice: 135_000,
    rating: 4.9,
    reviewCount: 156,
    highlights: {
      bn: [
        "৩ ধরনের হায়ালুরোনিক অ্যাসিড",
        "২৪ ঘণ্টার আর্দ্রতা",
        "প্রো-ভিটামিন বি৫ দিয়ে ত্বক শান্ত রাখে",
        "অয়েল-ফ্রি, নন-স্টিকি ফিনিশ",
      ],
      en: [
        "3 molecular weights of hyaluronic acid",
        "Up to 24 hours of hydration",
        "Pro-vitamin B5 helps calm the skin",
        "Oil-free, non-sticky finish",
      ],
    },
    badge: "bestseller",
    tone: "rose",
    kind: "dropper",
    featured: true,
  },
  {
    slug: "vitamin-c-serum",
    category: "skincare",
    name: { bn: "ভিটামিন সি ১৫% সিরাম", en: "Vitamin C 15% Serum" },
    shortDescription: {
      bn: "উজ্জ্বল ত্বক ও দাগ কমাতে",
      en: "For brighter skin and visibly faded dark spots",
    },
    description: {
      bn: "১৫% স্টেবল ভিটামিন সি ডেরিভেটিভ, ফেরুলিক অ্যাসিড ও ভিটামিন ই-এর সমন্বয়। ত্বকের উজ্জ্বলতা বাড়াতে, ডার্ক স্পট কমাতে এবং ফ্রি র‍্যাডিক্যাল থেকে সুরক্ষায় সহায়তা করে।",
      en: "15% stable vitamin C derivative paired with ferulic acid and vitamin E. Helps brighten the complexion, visibly fade dark spots and defend against free radicals.",
    },
    size: { bn: "৩০ মিলি", en: "30 ml" },
    packLabel: "VITAMIN C 15",
    price: 129_000,
    rating: 4.8,
    reviewCount: 122,
    highlights: {
      bn: [
        "১৫% স্টেবল ভিটামিন সি",
        "ফেরুলিক অ্যাসিড ও ভিটামিন ই",
        "ডার্ক স্পট কমাতে সহায়ক",
        "সকালের স্কিনকেয়ার রুটিনের জন্য",
      ],
      en: [
        "15% stable vitamin C",
        "With ferulic acid and vitamin E",
        "Helps fade the look of dark spots",
        "Made for your morning routine",
      ],
    },
    badge: "new",
    tone: "amber",
    kind: "dropper",
    featured: false,
  },
  {
    slug: "marine-collagen-peptides",
    category: "wellness",
    name: { bn: "মেরিন কোলাজেন পেপটাইড", en: "Marine Collagen Peptides" },
    shortDescription: {
      bn: "ত্বক, চুল ও নখের জন্য দৈনিক কোলাজেন",
      en: "Daily collagen for skin, hair and nails",
    },
    description: {
      bn: "টাইপ ১ মেরিন কোলাজেন পেপটাইড, প্রতি সার্ভিংয়ে ১০g। সহজে মেশে এবং স্বাদহীন, তাই সকালের কফি বা স্মুদিতেও যোগ করা যায়। ত্বকের স্থিতিস্থাপকতা, চুল ও নখের স্বাস্থ্যে সহায়তা করে।",
      en: "Type 1 marine collagen peptides, 10g per serving. Dissolves easily and stays taste-free, so it fits into your morning coffee or smoothie. Supports skin elasticity, hair and nail health.",
    },
    size: { bn: "২০০ গ্রাম পাউডার", en: "200 g powder" },
    packLabel: "MARINE COLLAGEN",
    price: 189_000,
    rating: 4.7,
    reviewCount: 88,
    highlights: {
      bn: [
        "প্রতি সার্ভিংয়ে ১০g টাইপ ১ কোলাজেন",
        "স্বাদহীন ও সহজে মেশে",
        "ত্বকের স্থিতিস্থাপকতায় সহায়ক",
        "কফি বা স্মুদিতে যোগ করার জন্য উপযোগী",
      ],
      en: [
        "10g type 1 collagen per serving",
        "Tasteless and dissolves easily",
        "Supports skin elasticity",
        "Easy to add to coffee or smoothies",
      ],
    },
    tone: "rose",
    kind: "pouch",
    featured: false,
  },
  {
    slug: "biotin-hair-oil",
    category: "haircare",
    name: { bn: "বায়োটিন হেয়ার গ্রোথ অয়েল", en: "Biotin Hair Growth Oil" },
    shortDescription: {
      bn: "চুলের ঘনত্ব ও স্বাস্থ্যকর স্ক্যাল্পের যত্ন",
      en: "Care for thicker-looking hair and a healthy scalp",
    },
    description: {
      bn: "বায়োটিন, রোজমেরি ও কালো জিরার তেলের হালকা মিশ্রণ। মাথার ত্বকে মালিশ করে রক্তসঞ্চালনে সহায়তা করতে এবং চুলকে পুষ্ট ও স্বাস্থ্যকর দেখাতে ব্যবহার করুন। ভেজা চুলে নয়, শুকনো স্ক্যাল্পে ব্যবহার করুন।",
      en: "A lightweight blend of biotin, rosemary and black seed oil. Massage into the scalp to support circulation and leave hair looking nourished and healthy. Use on a dry scalp, not wet hair.",
    },
    size: { bn: "১০০ মিলি", en: "100 ml" },
    packLabel: "BIOTIN HAIR OIL",
    price: 75_000,
    rating: 4.6,
    reviewCount: 64,
    highlights: {
      bn: [
        "বায়োটিন, রোজমেরি ও কালো জিরা",
        "স্ক্যাল্পে পুষ্টি যোগাতে সহায়ক",
        "নন-গ্রিজি হালকা ফর্মুলা",
        "সপ্তাহে ২–৩ বার ব্যবহারের জন্য",
      ],
      en: [
        "Biotin, rosemary and black seed oil",
        "Helps nourish the scalp",
        "Lightweight, non-greasy formula",
        "Made for 2–3 uses a week",
      ],
    },
    tone: "sage",
    kind: "bottle",
    featured: false,
  },
  {
    slug: "niacinamide-gentle-cleanser",
    category: "skincare",
    name: { bn: "নিয়াসিনামাইড জেন্টল ক্লিনজার", en: "Niacinamide Gentle Cleanser" },
    shortDescription: {
      bn: "ত্বকের প্রাকৃতিক ব্ল্যান্ড না নষ্ট করেই পরিষ্কার",
      en: "Cleanses without stripping your skin barrier",
    },
    description: {
      bn: "৫% নিয়াসিনামাইড, সিরামাইড ও ওটস এক্সট্র্যাক্টযুক্ত কোমল ক্লিনজার। অতিরিক্ত তেল ও দূষণ সরিয়ে ত্বককে পরিষ্কার রাখে, একইসাথে ত্বকের প্রাকৃতিক আর্দ্রতা রক্ষা করে। প্রতিদিন সকাল ও রাতে ব্যবহারযোগ্য।",
      en: "A gentle cleanser with 5% niacinamide, ceramides and oat extract. Lifts excess oil and impurities while respecting your skin's natural moisture barrier. Gentle enough for morning and night.",
    },
    size: { bn: "১৫০ মিলি", en: "150 ml" },
    packLabel: "GENTLE CLEANSER",
    price: 69_000,
    rating: 4.7,
    reviewCount: 143,
    highlights: {
      bn: [
        "৫% নিয়াসিনামাইড",
        "সিরামাইড ও ওটস এক্সট্র্যাক্ট",
        "ত্বকের আর্দ্রতা রক্ষা করে",
        "সালফেট-ফ্রি ফর্মুলা",
      ],
      en: [
        "5% niacinamide",
        "Ceramides and oat extract",
        "Helps protect the moisture barrier",
        "Sulfate-free formula",
      ],
    },
    tone: "sky",
    kind: "tube",
    featured: false,
  },
  {
    slug: "ashwagandha-ksm-66",
    category: "wellness",
    name: { bn: "অশ্বগন্ধা KSM-66", en: "Ashwagandha KSM-66" },
    shortDescription: {
      bn: "স্ট্রেস ও ঘুমের ভারসাম্যে সহায়ক",
      en: "Support for stress balance and better sleep",
    },
    description: {
      bn: "সর্বোচ্চ ঘনত্বের KSM-66 অশ্বগন্ধা রুট এক্সট্র্যাক্ট, প্রতি সার্ভিংয়ে ৬০০mg। দৈনন্দিন স্ট্রেস মোকাবিলা, শান্ত ঘুম এবং মানসিক ভারসাম্যে সহায়তা করে। পরীক্ষিত, রুট-অনলি ফর্মুলা।",
      en: "Full-spectrum KSM-66 ashwagandha root extract, 600mg per serving. Supports the body's response to everyday stress, calmer sleep and a balanced mood. A tested, root-only formula.",
    },
    size: { bn: "৬০টি ক্যাপসুল", en: "60 capsules" },
    packLabel: "ASHWAGANDHA",
    price: 95_000,
    rating: 4.8,
    reviewCount: 119,
    highlights: {
      bn: [
        "প্রতি সার্ভিংয়ে ৬০০mg KSM-66",
        "স্ট্রেস মোকাবিলায় সহায়ক",
        "ঘুম ও মেজাজের ভারসাম্যে",
        "রুট-অনলি, পরীক্ষিত ফর্মুলা",
      ],
      en: [
        "600mg KSM-66 per serving",
        "Helps the body adapt to everyday stress",
        "Supports sleep and mood balance",
        "Root-only, tested formula",
      ],
    },
    badge: "bestseller",
    tone: "lavender",
    kind: "jar",
    featured: false,
  },
];

export function getProduct(slug: string): Product | undefined {
  return products.find((product) => product.slug === slug);
}

export function getCategory(slug: string): Category | undefined {
  return categories.find((category) => category.slug === slug);
}

export function countByCategory(slug: string): number {
  return products.filter((product) => product.category === slug).length;
}

export function getFeaturedProducts(limit = 4): Product[] {
  return products.filter((product) => product.featured).slice(0, limit);
}

export function getRelatedProducts(product: Product, limit = 3): Product[] {
  const sameCategory = products.filter(
    (candidate) =>
      candidate.slug !== product.slug && candidate.category === product.category,
  );

  const others = products.filter(
    (candidate) =>
      candidate.slug !== product.slug && candidate.category !== product.category,
  );

  return [...sameCategory, ...others].slice(0, limit);
}
