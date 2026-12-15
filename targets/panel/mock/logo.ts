export const logoWidth = 240, logoHeight = 64, logoFileBytes = 32768, logoBytes = 16384;
export const logoFileError = 'Use a static PNG or WebP up to 240 × 64 pixels and 32 KiB.';
export const logoDataError = 'Invalid logo data.';
export interface Logo {revision: number; width: number; height: number; pixels: Uint8ClampedArray}

export function logoCrc(bytes: Uint8Array): number {
  let crc = 0xffffffff;
  for (const byte of bytes) {
    crc ^= byte;
    for (let bit = 0; bit < 8; ++bit) crc = crc >>> 1 ^ (crc & 1 ? 0xedb88320 : 0);
  }
  return (~crc) >>> 0;
}

const logoLimits = {width: logoWidth, height: logoHeight, bytes: logoFileBytes, error: logoFileError};

export function checkLogoPng(bytes: Uint8Array, limits = logoLimits): {width: number; height: number} {
  const fail = () => {throw Error(limits.error);};
  if (bytes.length < 57 || bytes.length > limits.bytes ||
      [137,80,78,71,13,10,26,10].some((byte,i)=>bytes[i]!==byte)) return fail();
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  let at = 8, width = 0, height = 0, data = false, end = false;
  while (at + 12 <= bytes.length) {
    const size = view.getUint32(at), next = at + 12 + size;
    if (next > bytes.length) return fail();
    const type = String.fromCharCode(...bytes.subarray(at+4, at+8));
    if (!/^[A-Za-z]{4}$/.test(type) || logoCrc(bytes.subarray(at+4,next-4)) !== view.getUint32(next-4) ||
        ['acTL','fcTL','fdAT'].includes(type)) return fail();
    if (at === 8) {
      if (type !== 'IHDR' || size !== 13) return fail();
      width = view.getUint32(at+8); height = view.getUint32(at+12);
      if (!width || width > limits.width || !height || height > limits.height) return fail();
    } else if (type === 'IHDR') return fail();
    if (type === 'IDAT') data ||= size > 0;
    if (type === 'IEND') {if (size || next !== bytes.length) return fail(); end = true; break;}
    at = next;
  }
  if (!data || !end) return fail();
  return {width, height};
}

// Check both canvas and bitstream dimensions before handing compressed data to the browser.
// The browser decoder then validates the actual compressed image, not just these headers.
export function checkLogoWebp(bytes: Uint8Array, limits = logoLimits): {width: number; height: number} {
  const fail = () => {throw Error(limits.error);};
  const tag = (at: number) => String.fromCharCode(...bytes.subarray(at,at+4));
  if (bytes.length < 26 || bytes.length > limits.bytes || tag(0) !== 'RIFF' || tag(8) !== 'WEBP') return fail();
  const view = new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  if (view.getUint32(4,true)+8 !== bytes.length) return fail();
  const bounded = (width: number,height: number) => {
    if (!width || width > limits.width || !height || height > limits.height) return fail();
    return {width,height};
  };
  let canvas: {width: number; height: number} | undefined, image: typeof canvas;
  let at=12;
  while (at+8 <= bytes.length) {
    const type=tag(at), size=view.getUint32(at+4,true), p=at+8, end=p+size, next=end+(size%2);
    if (next > bytes.length || (size%2 && bytes[end] !== 0) || type === 'ANIM' || type === 'ANMF') return fail();
    if (type === 'VP8X') {
      if (at !== 12 || size !== 10 || bytes[p]&0xc3 || bytes[p+1] || bytes[p+2] || bytes[p+3]) return fail();
      canvas=bounded(1+bytes[p+4]+(bytes[p+5]<<8)+(bytes[p+6]<<16),1+bytes[p+7]+(bytes[p+8]<<8)+(bytes[p+9]<<16));
    } else if (type === 'VP8 ' || type === 'VP8L') {
      if (image) return fail();
      if (type === 'VP8L') {
        if (size < 5 || bytes[p] !== 0x2f || bytes[p+4]&0xe0) return fail();
        const bits=view.getUint32(p+1,true);
        image=bounded((bits&0x3fff)+1,((bits>>>14)&0x3fff)+1);
      } else {
        if (size < 10 || bytes[p]&1 || bytes[p+3] !== 0x9d || bytes[p+4] !== 1 || bytes[p+5] !== 0x2a) return fail();
        image=bounded(view.getUint16(p+6,true)&0x3fff,view.getUint16(p+8,true)&0x3fff);
      }
    } else if (!canvas) return fail();
    at=next;
  }
  if (at !== bytes.length || !image || (canvas && (canvas.width !== image.width || canvas.height !== image.height))) return fail();
  return image;
}

export function decodeLogo(bytes: Uint8Array): Logo {
  const fail = () => {throw Error(logoDataError);};
  if (bytes.length < 16 || bytes.length > logoBytes || bytes.length % 4 ||
      bytes[0] !== 80 || bytes[1] !== 76 || bytes[2] !== 71 || bytes[3] !== 1) return fail();
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const revision = view.getUint32(4,true), width = view.getUint16(8,true), height = view.getUint16(10,true);
  if (width > logoWidth || height > logoHeight || (!width !== !height) ||
      logoCrc(bytes.subarray(16)) !== view.getUint32(12,true)) return fail();
  const pixels = new Uint8ClampedArray(width * height * 4);
  let pixel = 0;
  for (let at = 16; at < bytes.length; at += 4) {
    const count = bytes[at], rgb = bytes[at+1] | bytes[at+2] << 8;
    if (!count || pixel + count > width * height) return fail();
    const r = rgb >> 11, g = rgb >> 5 & 63, b = rgb & 31;
    for (let i = 0; i < count; ++i,++pixel) pixels.set([r << 3 | r >> 2,g << 2 | g >> 4,b << 3 | b >> 2,bytes[at+3]],pixel*4);
  }
  if (pixel !== width * height) return fail();
  return {revision, width, height, pixels};
}

export function encodeLogo(width: number, height: number, pixels: Uint8ClampedArray, revision = 0): Uint8Array {
  if (!Number.isInteger(width) || !Number.isInteger(height) || width < 0 || width > logoWidth ||
      height < 0 || height > logoHeight || (!width !== !height) || pixels.length !== width*height*4 ||
      !Number.isInteger(revision) || revision < 0 || revision > 0xffffffff) throw Error(logoDataError);
  const output = new Uint8Array(logoBytes), view = new DataView(output.buffer);
  output.set([80,76,71,1]); view.setUint32(4,revision,true);view.setUint16(8,width,true);view.setUint16(10,height,true);
  let at = 16;
  for (let pixel = 0; pixel < width * height; ++pixel) {
    const off = pixel * 4, alpha = pixels[off+3];
    const rgb = alpha ? (pixels[off] >> 3) << 11 | (pixels[off+1] >> 2) << 5 | pixels[off+2] >> 3 : 0;
    if (at > 16 && output[at-4] < 255 && output[at-3] === (rgb & 255) && output[at-2] === (rgb >> 8) && output[at-1] === alpha) ++output[at-4];
    else {
      if (at + 4 > logoBytes) throw Error('Use a simpler logo. The processed image must fit within 16 KiB.');
      output.set([1,rgb & 255,rgb >> 8,alpha],at);at += 4;
    }
  }
  view.setUint32(12,logoCrc(output.subarray(16,at)),true);
  return output.slice(0,at);
}

export function logoImage(bytes: Uint8Array): string {
  const logo = decodeLogo(bytes);
  if (!logo.width) return '';
  const canvas = document.createElement('canvas');canvas.width=logo.width;canvas.height=logo.height;
  const context = canvas.getContext('2d');
  if (!context) throw Error(logoDataError);
  context.putImageData(new ImageData(new Uint8ClampedArray(logo.pixels),logo.width,logo.height),0,0);
  return canvas.toDataURL('image/png');
}

export async function importLogo(file: File): Promise<Uint8Array> {
  if (!['image/png','image/webp'].includes(file.type) || !file.size || file.size > logoFileBytes) throw Error(logoFileError);
  const bytes = new Uint8Array(await file.arrayBuffer());
  const {width,height} = file.type === 'image/webp' ? checkLogoWebp(bytes) : checkLogoPng(bytes);
  const image = new Image();
  try {
    image.src = 'data:'+file.type+';base64,'+btoa(String.fromCharCode(...bytes));
    await image.decode();
    if (image.naturalWidth !== width || image.naturalHeight !== height) throw Error(logoFileError);
    const canvas = document.createElement('canvas');canvas.width=width;canvas.height=height;
    const context = canvas.getContext('2d');if (!context) throw Error(logoFileError);
    context.drawImage(image,0,0);
    return encodeLogo(width,height,context.getImageData(0,0,width,height).data);
  } catch (error) {
    if (error instanceof Error && error.message.startsWith('Use a simpler logo.')) throw error;
    throw Error(logoFileError);
  } finally {image.src='';}
}
