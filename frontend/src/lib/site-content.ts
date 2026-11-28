export type Bilingual = { bn: string; en: string };

export type InfoSection = {
  heading: Bilingual;
  paragraphs?: Bilingual[];
  bullets?: Bilingual[];
};

export type InfoFaq = {
  question: Bilingual;
  answer: Bilingual;
};

export type InfoPageContent = {
  title: Bilingual;
  intro: Bilingual;
  updated: Bilingual;
  sections: InfoSection[];
  faqs?: InfoFaq[];
};

export const aboutContent = {
  eyebrow: { bn: "আমাদের গল্প", en: "Our story" },
  title: {
    bn: "ভালো থাকার যত্ন, একটু সহজ করে",
    en: "Everyday wellness, made simpler",
  },
  storyHeading: {
    bn: "আমাদের যাত্রা শুরু হয় একটি সহজ প্রশ্ন থেকে",
    en: "Our journey started with a simple question",
  },
  intro: {
    bn: "ক্রস কার্ট বাংলাদেশের একটি স্বাধীন হেলথ ও বিউটি স্টোর—যেখানে ভিটামিন, সাপ্লিমেন্ট আর স্কিনকেয়ার পাওয়া যায় একটাই জায়গায়, পরিষ্কার তথ্য আর সৎ পরামর্শসহ।",
    en: "Cross Cart is an independent health and beauty store in Bangladesh—bringing vitamins, supplements and skincare together in one place, with clear information and honest advice.",
  },
  paragraphs: [
    {
      bn: "আমরা দেখেছি, ভালো পণ্য খুঁজতে গিয়ে মানুষকে অনেক দোকান, অনেক প্রতিশ্রুতি আর অনেক বিভ্রান্তির মধ্য দিয়ে যেতে হয়। কোনটি আসল, কোনটি আমার জন্য ঠিক, কীভাবে ব্যবহার করব—এসব প্রশ্নের উত্তর পাওয়া কঠিন হয়ে যায়। ক্রস কার্ট সেই ফাঁকটুকু কমাতে চায়।",
      en: "We saw how hard it can be to find good products—too many shops, too many promises, too much conflicting advice. Which one is authentic? Which one suits me? How should I use it? Cross Cart exists to make those questions easier.",
    },
    {
      bn: "আমরা অনুমোদিত সোর্স থেকে পণ্য সংগ্রহ করি, প্রতিটি ব্যাচ ও এক্সপায়ারি ট্র্যাক করি, এবং প্যাকেজিং থেকে শুরু করে ডেলিভারি পর্যন্ত প্রতিটি ধাপে যত্ন রাখি। আমাদের লক্ষ্য বড় হওয়া নয়—লক্ষ্য হলো প্রতিটি অর্ডার এমনভাবে পৌঁছানো যাতে আপনি আবার ফিরে আসতে চান।",
      en: "We source from authorized suppliers, track every batch and expiry date, and take care at every step—from packaging to delivery. Our goal isn't to be the biggest; it's to make every order arrive in a way that makes you want to come back.",
    },
  ],
  values: [
    {
      title: { bn: "যাচাই করা মান", en: "Verified quality" },
      body: {
        bn: "প্রতিটি পণ্য অনুমোদিত ব্র্যান্ড বা ডিস্ট্রিবিউটর থেকে সংগ্রহ করা হয়। ব্যাচ ও এক্সপায়ারি তথ্য আমাদের সিস্টেমে সংরক্ষিত থাকে।",
        en: "Every product is sourced from an authorized brand or distributor. Batch and expiry details are recorded in our system.",
      },
    },
    {
      title: { bn: "স্বচ্ছ তথ্য", en: "Honest information" },
      body: {
        bn: "উপাদান, ডোজ, সতর্কতা ও ব্যবহারের নিয়ম—বাংলা ও ইংরেজি দুই ভাষায় স্পষ্টভাবে লেখা থাকে, যাতে সিদ্ধান্ত নেওয়া সহজ হয়।",
        en: "Ingredients, dosage, warnings and how-to—clearly written in both Bangla and English so you can make an informed choice.",
      },
    },
    {
      title: { bn: "মানুষের যত্ন", en: "Care for people" },
      body: {
        bn: "প্রয়োজনে আমাদের টিম সরাসরি সহায়তা করে। পণ্য নিয়ে প্রশ্ন থাকলে, অর্ডার বদলাতে চাইলে বা কিছু বুঝতে না পারলে আমরা পাশে আছি।",
        en: "Our team is here when you need us—whether you have a product question, need to change an order, or simply want help understanding something.",
      },
    },
  ],
  stats: [
    { value: { bn: "১০০%", en: "100%" }, label: { bn: "অরিজিনাল পণ্য", en: "Authentic products" } },
    { value: { bn: "৭ দিন", en: "7 days" }, label: { bn: "সহজ রিটার্ন", en: "Easy returns" } },
    { value: { bn: "৮ বিভাগ", en: "8 divisions" }, label: { bn: "সারা দেশে ডেলিভারি", en: "Nationwide delivery" } },
  ],
  closing: {
    bn: "আপনার ভালো থাকার যাত্রায় আমরা একটি ছোট সঙ্গী হতে চাই—বিশ্বস্ত, স্বচ্ছ এবং মানুষের মতো।",
    en: "We want to be a small companion on your wellbeing journey—trusted, transparent and human.",
  },
};

export const infoContent: Record<string, InfoPageContent> = {
  faq: {
    title: { bn: "সাধারণ প্রশ্ন", en: "Frequently asked questions" },
    intro: {
      bn: "অর্ডার, ডেলিভারি, পেমেন্ট ও পণ্য নিয়ে সবচেয়ে বেশি জিজ্ঞাসিত প্রশ্নগুলোর উত্তর।",
      en: "Answers to the questions we hear most about orders, delivery, payments and products.",
    },
    updated: { bn: "সর্বশেষ হালনাগাদ: নভেম্বর ২০২৬", en: "Last updated: November 2026" },
    sections: [],
    faqs: [
      {
        question: { bn: "আপনাদের পণ্য কি ১০০% অরিজিনাল?", en: "Are your products 100% authentic?" },
        answer: {
          bn: "হ্যাঁ। আমরা অনুমোদিত ব্র্যান্ড ও ডিস্ট্রিবিউটর থেকে পণ্য সংগ্রহ করি। প্রতিটি ব্যাচের তথ্য সংরক্ষণ করি এবং প্রয়োজনে পণ্যের উৎস যাচাই করতে সহায়তা করি।",
          en: "Yes. We source from authorized brands and distributors, record batch details, and can help verify a product's origin if needed.",
        },
      },
      {
        question: { bn: "ডেলিভারি পেতে কত দিন লাগে?", en: "How long does delivery take?" },
        answer: {
          bn: "ঢাকার ভেতরে সাধারণত ১–২ কর্মদিবস, ঢাকার বাইরে ২–৪ কর্মদিবস। ঈদ বা বড় ছুটির সময় সামান্য বেশি সময় লাগতে পারে।",
          en: "Usually 1–2 working days inside Dhaka and 2–4 working days outside Dhaka. Timelines may be slightly longer around Eid or major holidays.",
        },
      },
      {
        question: { bn: "ক্যাশ অন ডেলিভারি আছে কি?", en: "Do you offer cash on delivery?" },
        answer: {
          bn: "হ্যাঁ, সারা বাংলাদেশে ক্যাশ অন ডেলিভারি পাওয়া যায়। বর্তমানে bKash, Nagad ও SSLCommerz প্রস্তুত করা হচ্ছে; চালু হলে জানানো হবে।",
          en: "Yes, cash on delivery is available nationwide. bKash, Nagad and SSLCommerz are being prepared and will be announced once live.",
        },
      },
      {
        question: { bn: "অর্ডার বাতিল বা পরিবর্তন করা যাবে?", en: "Can I cancel or change an order?" },
        answer: {
          bn: "পণ্য ডেলিভারিতে দেওয়ার আগে পর্যন্ত অর্ডার বাতিল বা ঠিকানা পরিবর্তন করা যায়। আমাদের হটলাইনে দ্রুত জানালে আমরা সহায়তা করব।",
          en: "You can cancel or update an address until the parcel is handed to the courier. Call our hotline as early as possible and we'll help.",
        },
      },
      {
        question: { bn: "পণ্য খোলা বা ব্যবহার করা হলে কি ফেরত দেওয়া যাবে?", en: "Can I return an opened product?" },
        answer: {
          bn: "সিল খোলা বা ব্যবহৃত কসমেটিক ও সাপ্লিমেন্ট সাধারণত ফেরত নেওয়া হয় না, স্বাস্থ্য ও নিরাপত্তার কারণে। অক্ষত ও অব্যবহৃত পণ্য ৭ দিনের মধ্যে ফেরত দেওয়া যায়।",
          en: "For health and safety reasons, opened or used cosmetics and supplements are generally not eligible for return. Unopened, unused products can be returned within 7 days.",
        },
      },
      {
        question: { bn: "পণ্যের ব্যবহার নিয়ে পরামর্শ পাওয়া যাবে?", en: "Can I get help choosing or using a product?" },
        answer: {
          bn: "অবশ্যই। আমাদের টিম সাধারণ তথ্য ও ব্যবহারবিধি জানাতে পারে। তবে কোনো রোগ, ঔষধ বা বিশেষ শারীরিক অবস্থার জন্য অবশ্যই একজন চিকিৎসকের পরামর্শ নিন।",
          en: "Absolutely. Our team can share general information and usage guidance. For any medical condition, medication or specific health concern, please consult a qualified doctor.",
        },
      },
    ],
  },
  shipping: {
    title: { bn: "ডেলিভারি নীতি", en: "Shipping policy" },
    intro: {
      bn: "সারা বাংলাদেশে যত্নে প্যাক করা পণ্য পৌঁছে দেওয়া হয়, ক্যাশ অন ডেলিভারিসহ।",
      en: "Carefully packed orders delivered across Bangladesh, with cash on delivery available.",
    },
    updated: { bn: "সর্বশেষ হালনাগাদ: নভেম্বর ২০২৬", en: "Last updated: November 2026" },
    sections: [
      {
        heading: { bn: "ডেলিভারি সময়", en: "Delivery times" },
        bullets: [
          { bn: "ঢাকার ভেতরে: সাধারণত ১–২ কর্মদিবস", en: "Inside Dhaka: usually 1–2 working days" },
          { bn: "ঢাকার বাইরে: সাধারণত ২–৪ কর্মদিবস", en: "Outside Dhaka: usually 2–4 working days" },
          { bn: "দূরবর্তী এলাকা বা ছুটির সময়ে ১–২ দিন বাড়তে পারে", en: "Remote areas or holidays may add 1–2 days" },
        ],
      },
      {
        heading: { bn: "ডেলিভারি চার্জ", en: "Delivery charges" },
        bullets: [
          { bn: "ঢাকার ভেতরে ৳৮০", en: "৳80 inside Dhaka" },
          { bn: "ঢাকার বাইরে ৳১২০", en: "৳120 outside Dhaka" },
          { bn: "৳৩,০০০+ অর্ডারে ঢাকার ভেতরে ফ্রি ডেলিভারি", en: "Free delivery inside Dhaka on orders over ৳3,000" },
        ],
      },
      {
        heading: { bn: "ট্র্যাকিং ও গ্রহণ", en: "Tracking and receiving" },
        paragraphs: [
          {
            bn: "অর্ডার কুরিয়ারে দেওয়ার পর SMS-এ ট্র্যাকিং তথ্য পাঠানো হয়। পণ্য গ্রহণ করার সময় প্যাকেজিং অক্ষত আছে কিনা দেখে নিন। কোনো সমস্যা হলে ডেলিভারির সময়েই আমাদের জানান।",
            en: "Once your order is handed to the courier, tracking details are sent by SMS. Please check that the packaging is intact when receiving. If anything looks wrong, let us know at delivery.",
          },
        ],
      },
    ],
  },
  returns: {
    title: { bn: "রিটার্ন ও রিফান্ড", en: "Returns and refunds" },
    intro: {
      bn: "অক্ষত ও অব্যবহৃত পণ্য ৭ দিনের মধ্যে ফেরত দেওয়া যায়। আপনার অভিজ্ঞতা আমাদের কাছে গুরুত্বপূর্ণ।",
      en: "Unopened and unused products can be returned within 7 days. Your experience matters to us.",
    },
    updated: { bn: "সর্বশেষ হালনাগাদ: নভেম্বর ২০২৬", en: "Last updated: November 2026" },
    sections: [
      {
        heading: { bn: "কখন ফেরত দেওয়া যাবে", en: "When a return is eligible" },
        bullets: [
          { bn: "পণ্য অব্যবহৃত, অক্ষত ও মূল প্যাকেজিংয়ে", en: "The product is unused, intact and in its original packaging" },
          { bn: "ডেলিভারির ৭ দিনের মধ্যে অনুরোধ", en: "The request is made within 7 days of delivery" },
          { bn: "ভুল, ক্ষতিগ্রস্ত বা মেয়াদোত্তীর্ণ পণ্য পৌঁছালে", en: "The wrong, damaged or expired product was delivered" },
        ],
      },
      {
        heading: { bn: "কোন পণ্য ফেরত নেওয়া হয় না", en: "What can't be returned" },
        bullets: [
          { bn: "খোলা বা ব্যবহৃত সাপ্লিমেন্ট, কসমেটিক বা স্কিনকেয়ার", en: "Opened or used supplements, cosmetics or skincare" },
          { bn: "স্বাস্থ্য ও নিরাপত্তার কারণে কিছু ব্যক্তিগত যত্নের পণ্য", en: "Certain personal-care products for health and safety reasons" },
          { bn: "অফার বা ছাড়ে কেনা পণ্য, যদি না তা ত্রুটিপূর্ণ হয়", en: "Items bought on clearance or final sale, unless faulty" },
        ],
      },
      {
        heading: { bn: "রিফান্ড প্রক্রিয়া", en: "Refund process" },
        paragraphs: [
          {
            bn: "অনুরোধ পাওয়ার পর আমাদের টিম ১–২ কর্মদিবসের মধ্যে যোগাযোগ করে। পণ্য ফেরত পাওয়ার পর যাচাই করে ৩–৭ কর্মদিবসের মধ্যে মূল পেমেন্ট পদ্ধতিতে রিফান্ড করা হয়। ক্যাশ অন ডেলিভারিতে বিকাশ বা ব্যাংক ট্রান্সফারে রিফান্ড দেওয়া হয়।",
            en: "Our team responds within 1–2 working days of your request. Once the return is received and checked, the refund is issued within 3–7 working days via the original payment method. For cash on delivery, refunds are sent via bKash or bank transfer.",
          },
        ],
      },
    ],
  },
  privacy: {
    title: { bn: "প্রাইভেসি পলিসি", en: "Privacy policy" },
    intro: {
      bn: "আপনার ব্যক্তিগত তথ্য কীভাবে সংগ্রহ, ব্যবহার ও সুরক্ষিত রাখা হয় তার সংক্ষিপ্ত ও স্পষ্ট ব্যাখ্যা।",
      en: "A clear summary of what personal information we collect, how we use it and how we protect it.",
    },
    updated: { bn: "সর্বশেষ হালনাগাদ: নভেম্বর ২০২৬", en: "Last updated: November 2026" },
    sections: [
      {
        heading: { bn: "আমরা কী তথ্য সংগ্রহ করি", en: "What we collect" },
        bullets: [
          { bn: "নাম, ইমেইল, ফোন নম্বর ও ডেলিভারি ঠিকানা", en: "Name, email, phone number and delivery address" },
          { bn: "অর্ডার, পেমেন্টের ধরন ও ডেলিভারির তথ্য", en: "Order, payment method and delivery details" },
          { bn: "ডিভাইস, ব্রাউজার ও সাইট ব্যবহারের সাধারণ তথ্য", en: "General device, browser and site-usage information" },
        ],
      },
      {
        heading: { bn: "তথ্য কীভাবে ব্যবহার করা হয়", en: "How we use it" },
        bullets: [
          { bn: "অর্ডার প্রক্রিয়া, ডেলিভারি ও গ্রাহক সহায়তার জন্য", en: "To process orders, deliver products and support you" },
          { bn: "অর্ডার আপডেট, সিকিউরিটি ও প্রতারণা প্রতিরোধে", en: "For order updates, security and fraud prevention" },
          { bn: "আপনার সম্মতিতে অফার ও নতুন পণ্যের খবর পাঠাতে", en: "To send offers and product news when you opt in" },
        ],
      },
      {
        heading: { bn: "শেয়ারিং ও সুরক্ষা", en: "Sharing and security" },
        paragraphs: [
          {
            bn: "অর্ডার ডেলিভারির জন্য প্রয়োজনীয় তথ্য কুরিয়ার বা পেমেন্ট পার্টনারকে দেওয়া হয়। আমরা পাসওয়ার্ড কখনো প্লেইন টেক্সটে সংরক্ষণ করি না; পাসওয়ার্ড Argon2id দিয়ে হ্যাশ করা হয়। অ্যাক্সেস টোকেন স্বল্পমেয়াদি এবং রিফ্রেশ টোকেন শুধু HttpOnly কুকিতে রাখা হয়।",
            en: "We share only the information needed for delivery with couriers or payment partners. Passwords are never stored in plain text; they are hashed with Argon2id. Access tokens are short-lived and refresh tokens live only in HttpOnly cookies.",
          },
        ],
      },
      {
        heading: { bn: "আপনার অধিকার", en: "Your choices" },
        bullets: [
          { bn: "আপনার তথ্য দেখতে, সংশোধন করতে বা মুছতে অনুরোধ করতে পারেন", en: "Request access, correction or deletion of your data" },
          { bn: "মার্কেটিং ইমেইল থেকে যেকোনো সময় আনসাবস্ক্রাইব করতে পারেন", en: "Unsubscribe from marketing emails at any time" },
          { bn: "গোপনীয়তা সংক্রান্ত প্রশ্নে আমাদের সাথে যোগাযোগ করতে পারেন", en: "Contact us with any privacy-related question" },
        ],
      },
    ],
  },
  terms: {
    title: { bn: "শর্তাবলি", en: "Terms of service" },
    intro: {
      bn: "ক্রস কার্ট ব্যবহার করে অর্ডার করার আগে এই সাধারণ শর্তগুলো পড়ে নিন।",
      en: "Please read these general terms before placing an order with Cross Cart.",
    },
    updated: { bn: "সর্বশেষ হালনাগাদ: নভেম্বর ২০২৬", en: "Last updated: November 2026" },
    sections: [
      {
        heading: { bn: "অর্ডার ও মূল্য", en: "Orders and pricing" },
        bullets: [
          { bn: "সব মূল্য বাংলাদেশি টাকায় (BDT) এবং প্রযোজ্য ক্ষেত্রে ডেলিভারি চার্জ আলাদা", en: "All prices are in Bangladeshi Taka (BDT); delivery charges are separate where applicable" },
          { bn: "অর্ডার নিশ্চিত হওয়ার আগে আমরা স্টক ও মূল্য যাচাই করি", en: "We verify stock and pricing before confirming an order" },
          { bn: "দাম বা পণ্যের তথ্যে ভুল থাকলে আমরা অর্ডার বাতিল বা সমন্বয়ের অধিকার রাখি", en: "If a price or product detail is incorrect, we may cancel or adjust the order" },
        ],
      },
      {
        heading: { bn: "পেমেন্ট", en: "Payment" },
        paragraphs: [
          {
            bn: "বর্তমানে ক্যাশ অন ডেলিভারি চালু আছে। অনলাইন পেমেন্ট (bKash, Nagad, SSLCommerz) চালু হলে তাদের নিজস্ব শর্ত ও নিরাপত্তা প্রক্রিয়া প্রযোজ্য হবে।",
            en: "Cash on delivery is currently available. When online payments (bKash, Nagad, SSLCommerz) launch, their own terms and security processes will apply.",
          },
        ],
      },
      {
        heading: { bn: "ডেলিভারি ও ঝুঁকি", en: "Delivery and risk" },
        paragraphs: [
          {
            bn: "আমরা বিশ্বস্ত কুরিয়ার পার্টনারের মাধ্যমে পণ্য পাঠাই। ডেলিভারির সময় পণ্য গ্রহণ করার পর ঝুঁকি ক্রেতার কাছে হস্তান্তরিত হয়। ঠিকানা ভুল বা অসম্পূর্ণ হলে ডেলিভারি বিলম্বিত বা ব্যর্থ হতে পারে।",
            en: "We ship through trusted courier partners. Risk passes to the customer upon delivery. Incorrect or incomplete addresses may delay or prevent delivery.",
          },
        ],
      },
      {
        heading: { bn: "রিটার্ন ও রিফান্ড", en: "Returns and refunds" },
        paragraphs: [
          {
            bn: "রিটার্ন ও রিফান্ড আমাদের রিটার্ন নীতির অধীনে পরিচালিত হয়। বিস্তারিত জানতে রিটার্ন ও রিফান্ড পাতাটি দেখুন।",
            en: "Returns and refunds are handled under our returns policy. See the returns and refunds page for details.",
          },
        ],
      },
      {
        heading: { bn: "দায়সীমা", en: "Limitation of liability" },
        paragraphs: [
          {
            bn: "সাপ্লিমেন্ট ও স্কিনকেয়ার পণ্য কোনো রোগের চিকিৎসার বিকল্প নয়। ব্যবহারের আগে লেবেল ও সতর্কতা পড়ুন এবং প্রয়োজনে চিকিৎসকের পরামর্শ নিন। পণ্য ভুলভাবে ব্যবহারের ফলে হওয়া ক্ষতির জন্য ক্রস কার্ট দায়ী নয়।",
            en: "Supplements and skincare are not a substitute for medical treatment. Read labels and warnings, and consult a doctor where needed. Cross Cart is not liable for harm caused by incorrect use of a product.",
          },
        ],
      },
    ],
  },
};
