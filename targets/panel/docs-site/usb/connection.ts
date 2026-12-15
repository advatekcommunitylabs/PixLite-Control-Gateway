import type {Transport} from 'esptool-js';

// The transport reports read errors, but a checked panel may sit idle until
// Install is clicked. Listen to the selected port itself during that gap.
export function watchUsb(link: Transport, invalidate: () => void) {
  const port = link.device;
  let disconnected = false;
  const lost = () => {
    if (disconnected) return;
    disconnected = true;
    invalidate();
  };
  port.addEventListener('disconnect', lost);
  link.setDeviceLostCallback(lost);
  return {
    get disconnected() { return disconnected; },
    async close() {
      // A later connection can reuse the same SerialPort instance.
      port.removeEventListener('disconnect', lost);
      link.setDeviceLostCallback(null);
      if (port.readable || port.writable) await link.disconnect();
    },
  };
}
