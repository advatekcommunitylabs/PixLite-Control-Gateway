/// <reference types="w3c-web-serial" />
import {ESPLoader, Transport} from 'esptool-js';
import {watchUsb} from './connection.ts';
import {runUsbWrite,showPanelSetup} from './finish.ts';
import {checkUpdate, install, panelSecurityLocked, parseRelease, verifyImage, type Device, type Inspection} from './install.ts';

const status = document.querySelector<HTMLParagraphElement>('#status')!;
const releasePath = document.querySelector<HTMLParagraphElement>('#release-path')!;
const ready = document.querySelector<HTMLInputElement>('#ready')!;
const connect = document.querySelector<HTMLButtonElement>('#connect')!;
const apply = document.querySelector<HTMLButtonElement>('#install')!;
const disconnect = document.querySelector<HTMLButtonElement>('#disconnect')!;
const show = (message: string)=>{ status.textContent = message; };
let session: ReturnType<typeof watchUsb> | null = null;
let device: Device | null = null;
let checked: Inspection | null = null;
let busy = false;
let finished = false;

const response = await fetch('./release.json',{redirect:'error',cache:'no-store'}).catch(()=>null);
const catalog: unknown = await response?.json().catch(()=>null);
if (!catalog) {
  show('This build has no approved installation package. The guide describes the current recovery options.');
} else if (!isSecureContext || typeof navigator.serial?.requestPort !== 'function') {
  show('Open this installer in Chrome or Edge over HTTPS, or use the offline copy from localhost.');
} else {
  try {
    const policy = parseRelease(catalog);
    const file = await fetch('./app.bin',{redirect:'error',cache:'no-store'});
    if (!file.ok) throw Error('The signed app is missing from this installer.');
    const reader = file.body?.getReader();
    if (!reader) throw Error('The signed app could not be loaded.');
    const image = new Uint8Array(policy.app.size);
    let count = 0;
    try {
      for (;;) {
        const next = await reader.read();
        if (next.done) break;
        if (next.value.length > image.length-count) throw Error('The installer file is larger than declared.');
        image.set(next.value,count);
        count += next.value.length;
      }
    } finally { await reader.cancel(); }
    await verifyImage(policy,image);
    if (count !== image.length) throw Error('The installer file ended early.');
    const sourceReleases = policy.current.map(app => app.release).join(', ');
    const releaseLabel = policy.current.length === 1 ? 'release' : 'releases';
    releasePath.textContent = `Update to signed release ${policy.app.release} from ${releaseLabel} ${sourceReleases}.`;
    releasePath.hidden = false;

    function controls() {
      ready.disabled = finished || busy || !!session;
      connect.disabled = finished || busy || !!session || !ready.checked;
      apply.disabled = finished || busy || !ready.checked || !device || !checked;
      disconnect.disabled = finished || busy || !session;
    }
    async function close() {
      checked = device = null;
      await session?.close();
      session = null;
    }
    ready.addEventListener('change', controls);
    connect.addEventListener('click', async()=>{
      if (!ready.checked || busy || session || finished) return;
      busy = true;
      controls();
      try {
        const port = await navigator.serial.requestPort({filters:[{usbVendorId:0x303a,usbProductId:0x1001}]});
        const identity = port.getInfo();
        if (identity.usbVendorId !== 0x303a || identity.usbProductId !== 0x1001) throw Error('Select the panel’s native USB serial port.');
        const link = new Transport(port);
        const connection = watchUsb(link, () => {
          ready.checked = false;
          checked = device = null;
          if (!busy && !finished) {
            show('USB disconnected. Select Disconnect, reconnect the panel and check again.');
            controls();
          }
        });
        session = connection;
        const loader = new ESPLoader({transport:link,baudrate:460800});
        show('Checking USB hardware and the confirmed app. This can take a minute.');
        await loader.main();
        const security = await loader.getSecurityInfo();
        const candidate: Device = {
          chipId: security.chipId ?? 0,
          flashSize: await loader.detectFlashSize(),
          locked: panelSecurityLocked(loader.IS_STUB, loader.secureDownloadMode, security),
          read: (address,size)=>loader.readFlash(address,size),
          write: async (address,bytes)=>{
            if (connection.disconnected) throw Error('USB disconnected.');
            await loader.writeFlash({fileArray:[{address,data:bytes}],
              flashMode:'keep',flashFreq:'keep',flashSize:'keep',eraseAll:false,compress:true});
          },
        };
        const result = await checkUpdate(candidate,policy);
        // The last bytes may already be buffered when USB disappears.
        // Never reinstate a check invalidated by the disconnect callback.
        if (connection.disconnected) throw Error('USB disconnected. Reconnect the panel and check again.');
        if (result.installed) {
          finished = true;
          const message = `Signed release ${result.release} is already installed and confirmed. No changes made.`;
          show(message);
          try { showPanelSetup(); }
          finally { await close().catch(()=>show(message+' Unplug USB to close the connection.')); }
          return;
        }
        device = candidate;
        checked = result.inspection;
        show('Release '+checked.release+' is confirmed. Release '+policy.app.release+' is ready to install.');
      } catch (error) {
        ready.checked = false;
        show(error instanceof Error && error.name !== 'NotFoundError' ? error.message : 'No USB port was selected.');
        await close().catch(()=>undefined);
      } finally { busy = false; controls(); }
    });
    apply.addEventListener('click', async()=>{
      if (!device || !checked || busy || finished || !ready.checked) return;
      const target = device, inspection = checked;
      checked = null;
      finished = true;
      controls();
      await runUsbWrite(() => install(target,policy,image,inspection,show), close, show,
        `App and trial boot selection verified. After restart, check Firmware for release ${policy.app.release}.`,
        'Unplug USB, reconnect power and check the running release before reopening the installer.',showPanelSetup);
    });
    disconnect.addEventListener('click', async()=>{
      if (busy || finished) return;
      busy = true;
      controls();
      try { await close(); show('USB port closed. Reconnect power to restart the panel if needed.'); }
      catch { show('The port could not be closed. Unplug USB before checking again.'); }
      finally { busy = false; controls(); }
    });
    show('Signed release '+policy.app.release+' is available. Check the panel before installing.');
    controls();
  } catch (error) {
    show(error instanceof Error ? error.message : 'This installer package could not be read.');
  }
}
