import {checkLogoPng, checkLogoWebp} from '../mock/logo.ts';
import {PanelEthernetAccessError} from './ethernet.ts';

const side = 480, imageBytes = side * side * 2, headerBytes = 8;
const limits = {width: 2048, height: 2048, bytes: 256 * 1024,
  error: 'Use a static PNG, JPEG or WebP up to 2048 × 2048 pixels and 256 KiB.'};

export const screensaverReadError = 'Screensaver storage unavailable.';
export const screensaverSaveError = 'Settings unconfirmed. Refresh to check.';
export interface Screensaver {
  revision: number;
  mode: number;
  pixels: Uint8Array | null;
}
export interface ScreensaverUpdate extends Screensaver {remove: boolean}

function jpegSize(bytes: Uint8Array) {
  const invalid = () => {throw Error(limits.error);};
  if (bytes[0] !== 0xff || bytes[1] !== 0xd8 || bytes.at(-2) !== 0xff || bytes.at(-1) !== 0xd9) return invalid();
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  let offset = 2;
  while (offset + 4 <= bytes.length) {
    if (bytes[offset++] !== 0xff) return invalid();
    while (bytes[offset] === 0xff) offset++;
    if (offset + 3 > bytes.length) return invalid();
    const marker = bytes[offset++], length = view.getUint16(offset);
    if (length < 2 || offset + length > bytes.length || marker === 0xda ||
        (marker === 0xe2 && length >= 6 && bytes.subarray(offset + 2, offset + 6).join() === '77,80,70,0')) return invalid();
    if ([0xc0, 0xc1, 0xc2].includes(marker)) {
      if (length < 8) return invalid();
      const height = view.getUint16(offset + 3), width = view.getUint16(offset + 5);
      if (!width || width > limits.width || !height || height > limits.height) return invalid();
      return {width, height};
    }
    offset += length;
  }
  return invalid();
}

function frameCanvas() {
  const canvas = document.createElement('canvas');
  canvas.width = canvas.height = side;
  const context = canvas.getContext('2d', {alpha: false});
  if (!context) throw Error(screensaverReadError);
  return {canvas, context};
}

export async function importScreensaver(file: File): Promise<Uint8Array> {
  if (!file.size || file.size > limits.bytes || !['image/png', 'image/jpeg', 'image/webp'].includes(file.type))
    throw Error(limits.error);
  const bytes = new Uint8Array(await file.arrayBuffer());
  const {width, height} = file.type === 'image/png' ? checkLogoPng(bytes, limits)
    : file.type === 'image/webp' ? checkLogoWebp(bytes, limits) : jpegSize(bytes);
  const image = await createImageBitmap(file, {imageOrientation: 'none'}).catch(() => {throw Error(limits.error);});
  try {
    if (image.width !== width || image.height !== height) throw Error(limits.error);
    const {context} = frameCanvas();
    context.fillStyle = '#000';
    context.fillRect(0, 0, side, side);
    const scale = Math.min(side / width, side / height, 1);
    const w = Math.max(1, Math.floor(width * scale)), h = Math.max(1, Math.floor(height * scale));
    context.imageSmoothingQuality = 'high';
    context.drawImage(image, Math.floor((side - w) / 2), Math.floor((side - h) / 2), w, h);
    const rgba = context.getImageData(0, 0, side, side).data;
    const result = new Uint8Array(imageBytes), view = new DataView(result.buffer);
    for (let at = 0; at < rgba.length; at += 4)
      view.setUint16(at / 2, (rgba[at] >> 3) << 11 | (rgba[at + 1] >> 2) << 5 | rgba[at + 2] >> 3, true);
    return result;
  } finally {image.close();}
}

export function screensaverImage(pixels: Uint8Array | null) {
  if (!pixels) return '';
  if (pixels.length !== imageBytes) throw Error(screensaverReadError);
  const {canvas, context} = frameCanvas();
  const frame = context.createImageData(side, side);
  const view = new DataView(pixels.buffer, pixels.byteOffset, pixels.byteLength);
  for (let at = 0; at < pixels.length; at += 2) {
    const value = view.getUint16(at, true), red = value >> 11, green = value >> 5 & 63, blue = value & 31;
    frame.data[at * 2] = red << 3 | red >> 2;
    frame.data[at * 2 + 1] = green << 2 | green >> 4;
    frame.data[at * 2 + 2] = blue << 3 | blue >> 2;
    frame.data[at * 2 + 3] = 255;
  }
  context.putImageData(frame, 0, 0);
  return canvas.toDataURL('image/png');
}

export async function requestScreensaver(code: string, signal: AbortSignal, update?: ScreensaverUpdate): Promise<Screensaver> {
  const headers: Record<string, string> = {Authorization: 'Basic ' + btoa('admin:' + code)};
  let body: ArrayBuffer | undefined;
  if (update) {
    const bytes = new Uint8Array(headerBytes + (update.pixels?.length ?? 0));
    bytes.set([83, 1, update.mode, update.remove ? 2 : update.pixels ? 1 : 0]);
    new DataView(bytes.buffer).setUint32(4, update.revision, true);
    if (update.pixels) bytes.set(update.pixels, headerBytes);
    body = bytes.buffer;
    headers['Content-Type'] = 'application/octet-stream';
    headers['X-Advatek-Profile'] = '1';
  }
  const response = await fetch('/api/screensaver', {method: update ? 'PUT' : 'GET', headers, body,
    cache: 'no-store', credentials: 'omit', redirect: 'error', signal: AbortSignal.any([signal, AbortSignal.timeout(15000)])});
  if ([401,403].includes(response.status)) throw new PanelEthernetAccessError('Admin session expired. Sign in again.');
  const fail = () => {throw Error(update ? screensaverSaveError : screensaverReadError);};
  if (!response.ok || !response.body) return fail();
  const reader = response.body.getReader();
  const bytes = new Uint8Array(headerBytes + imageBytes);
  let offset = 0;
  try {
    while (true) {
      const {done, value} = await reader.read();
      if (done) break;
      if (offset + value.length > bytes.length) return fail();
      bytes.set(value, offset);
      offset += value.length;
    }
  } finally {await reader.cancel(); reader.releaseLock();}
  const mode = bytes[2], hasImage = bytes[3], revision = new DataView(bytes.buffer).getUint32(4, true);
  if (bytes[0] !== 83 || bytes[1] !== 1 || mode > 2 || hasImage > 1 || offset !== headerBytes + hasImage * imageBytes)
    return fail();
  const pixels = hasImage ? bytes.subarray(headerBytes) : null;
  if (update && (revision !== update.revision + 1 || mode !== update.mode || (update.remove && pixels) ||
      (update.pixels && (!pixels || update.pixels.some((byte,i) => pixels[i] !== byte))))) return fail();
  return {revision, mode, pixels};
}
