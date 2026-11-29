// Keep these in sync with Footer.phone in messages/bn.json and messages/en.json.
export const SUPPORT_PHONE = "+919830012345";
export const SUPPORT_WHATSAPP = "919830012345";

export function whatsappHref(message: string) {
  return `https://wa.me/${SUPPORT_WHATSAPP}?text=${encodeURIComponent(message)}`;
}
