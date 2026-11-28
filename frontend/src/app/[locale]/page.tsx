import { Bestsellers } from "@/components/home/bestsellers";
import { CategoryGrid } from "@/components/home/category-grid";
import { Hero } from "@/components/home/hero";
import { NewsletterSection } from "@/components/home/newsletter-section";
import { StorySection } from "@/components/home/story-section";
import { Testimonials } from "@/components/home/testimonials";
import { TrustStrip } from "@/components/home/trust-strip";

export default function HomePage() {
  return (
    <>
      <Hero />
      <TrustStrip />
      <CategoryGrid />
      <Bestsellers />
      <StorySection />
      <Testimonials />
      <NewsletterSection />
    </>
  );
}
