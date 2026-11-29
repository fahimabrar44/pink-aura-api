export type CloudinaryImage = {
  secure_url: string;
  public_id: string;
  width: number;
  height: number;
  format: string;
};

export function cloudinaryConfigured(): boolean {
  return Boolean(
    process.env.NEXT_PUBLIC_CLOUDINARY_CLOUD_NAME &&
      process.env.NEXT_PUBLIC_CLOUDINARY_UPLOAD_PRESET,
  );
}

export async function uploadProductImage(
  file: File,
): Promise<CloudinaryImage> {
  const cloudName = process.env.NEXT_PUBLIC_CLOUDINARY_CLOUD_NAME;
  const uploadPreset = process.env.NEXT_PUBLIC_CLOUDINARY_UPLOAD_PRESET;

  if (!cloudName || !uploadPreset) {
    throw new Error(
      "Cloudinary upload is not configured. Add NEXT_PUBLIC_CLOUDINARY_CLOUD_NAME and NEXT_PUBLIC_CLOUDINARY_UPLOAD_PRESET.",
    );
  }

  if (!file.type.startsWith("image/")) {
    throw new Error(`${file.name} is not an image.`);
  }

  if (file.size > 8 * 1024 * 1024) {
    throw new Error(`${file.name} is larger than 8MB.`);
  }

  const form = new FormData();
  form.append("file", file);
  form.append("upload_preset", uploadPreset);

  const response = await fetch(
    `https://api.cloudinary.com/v1_1/${encodeURIComponent(cloudName)}/image/upload`,
    { method: "POST", body: form },
  );

  if (!response.ok) {
    const detail = await response.text();
    throw new Error(
      `Cloudinary upload failed for ${file.name}. ${detail.slice(0, 160)}`,
    );
  }

  const payload = (await response.json()) as CloudinaryImage;

  if (!payload.secure_url || !payload.public_id) {
    throw new Error(`Cloudinary returned an incomplete response for ${file.name}.`);
  }

  return payload;
}
