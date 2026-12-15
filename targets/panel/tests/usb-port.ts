// Only substituted for esptool-js by the in-memory browser regression build.
// Writes stay in this fixture. A real serial device cannot be selected.
import {bootSector,metadata,sector,slots} from '../docs-site/usb/install.ts';

const port = Object.assign(new EventTarget(), {
  getInfo: () => ({usbVendorId:0x303a, usbProductId:0x1001}),
});
Object.defineProperty(navigator, 'serial', {value:{getPorts:async()=>[port], requestPort:async()=>port}});
const unplug = () => port.dispatchEvent(new Event('disconnect'));
window.addEventListener('test-unplug', unplug);

export class Transport {
  device = port;
  lost: (()=>void) | null = null;
  setDeviceLostCallback(callback: (()=>void) | null) { this.lost = callback; }
}

export class ESPLoader {
  IS_STUB = true;
  secureDownloadMode = false;
  chip = {readMac:async()=>'02:00:00:00:00:01'};
  flash = new Uint8Array(0x1000000).fill(255);
  async main() {
    const recheck = new URLSearchParams(location.search).get('recheck');
    const current = recheck || location.search.includes('mode=recovery') ? 'app.bin' : 'old.bin';
    for (const [address,path] of [[0,'bootloader.bin'],[0x8000,'partitions.bin'],[slots[0],current]] as const) {
      this.flash.set(new Uint8Array(await (await fetch(path)).arrayBuffer()), address);
    }
    const record = bootSector(1);
    if (recheck === 'damaged') this.flash[slots[0]+321] ^= 1;
    new DataView(record.buffer).setUint32(24,recheck === 'pending' ? 1 : 2,true);
    this.flash.set(record,metadata);
  }
  async getSecurityInfo() { return {chipId:9,flags:0,flashCryptCnt:0,keyPurposes:[0,0,0,0,0,0,0]}; }
  async detectFlashSize() { return '16MB'; }
  async readFlashId() { return 0x184046; }
  async flashMd5sum(address:number) {
    if (address && location.search.includes('loss=check')) unplug();
    return '0'.repeat(32);
  }
  async readFlash(address:number, size:number) {
    if (address === slots[0] && size > sector && location.search.includes('loss=check')) unplug();
    return this.flash.slice(address,address+size);
  }
  async writeFlash({fileArray}: {fileArray: {address:number; data:Uint8Array}[]}) {
    document.documentElement.dataset.writeAttempt = 'yes';
    if (!location.search.includes('fixture=success')) throw Error('Simulated failed write.');
    for (const {address,data} of fileArray) this.flash.set(data,address);
  }
}
