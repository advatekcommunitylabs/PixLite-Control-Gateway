/// <reference types="w3c-web-serial" />
import {ESPLoader, Transport} from 'esptool-js';
import {watchUsb} from './connection.ts';
import {runUsbWrite,showPanelSetup} from './finish.ts';
import {digest,inspectMissingRecovery,parseRelease,seedRecovery,type Device,type Inspection} from './install.ts';
import {checkStock, installStock, prepare, identitySize, type StockDevice} from './stock-install.ts';

const status = document.querySelector<HTMLParagraphElement>('#status')!;
const ready = document.querySelector<HTMLInputElement>('#ready')!;
const connect = document.querySelector<HTMLButtonElement>('#connect')!;
const install = document.querySelector<HTMLButtonElement>('#install')!;
const disconnect = document.querySelector<HTMLButtonElement>('#disconnect')!;
const recoverySetup = document.querySelector<HTMLAnchorElement>('#recovery-setup')!;
const show = (message: string) => {status.textContent = message;};
const filter = {usbVendorId:0x303a,usbProductId:0x1001};
const recoveryMode = new URLSearchParams(location.search).get('mode') === 'recovery';
let session: ReturnType<typeof watchUsb> | null = null;
let device: (StockDevice & Device) | null = null;
let recoveryInspection: Inspection | null = null;
let busy = false;
let finished = false;

if (recoveryMode) {
  document.title = 'Finish Touch Panel installation';
  document.querySelector('h1')!.textContent = document.title;
  document.querySelector('#intro')!.textContent = 'Step 2 of 2. Save a working copy on the panel.';
  document.querySelector('#purpose')!.textContent = 'The installer checks that release 103 started successfully, then writes the same signed firmware to the second slot. If the new copy fails to start, the panel can return to the first one.';
  document.querySelector('#install-step')!.textContent = 'Check the panel, then select Save firmware copy. Wait for verification.';
  document.querySelector('#confirm-step')!.textContent = 'Restart again. Check Firmware in the panel workspace before setting up cues.';
  document.querySelector('#write-note')!.textContent = 'Keep power and USB connected until verification finishes. See the included README for recovery.';
  document.querySelector('#ready-copy')!.textContent = 'I restarted the panel after installing release 103 and waited for Device setup.';
  connect.textContent = 'Check panel over USB';
  install.textContent = 'Save firmware copy';
  recoverySetup.hidden = true;
}

function controls() {
  // Allow a fresh visit to resume after restart, but never during a USB operation.
  recoverySetup.hidden = recoveryMode || busy || !!session || finished;
  ready.disabled = busy || !!session || finished;
  connect.disabled = busy || !ready.checked || !!session || finished;
  install.disabled = busy || !ready.checked || !device || finished;
  disconnect.disabled = finished || busy || !session;
}

async function close() {
  device = null;
  recoveryInspection = null;
  await session?.close();
  session = null;
}

async function localFile(name: string, max: number, options?: RequestInit) {
  const response = await fetch(name,{...options,redirect:'error',cache:'no-store'});
  if (!response.ok) throw Error('A local installer file or the identity generator is unavailable.');
  const reader = response.body?.getReader();
  if (!reader) throw Error('A local installer response cannot be read.');
  const bytes = new Uint8Array(max);
  let offset = 0;
  try {
    for (;;) {
      const chunk = await reader.read();
      if (chunk.done) return {bytes:bytes.slice(0,offset),headers:response.headers};
      if (chunk.value.length > max-offset) throw Error('An installer response exceeds its size limit.');
      bytes.set(chunk.value,offset);
      offset += chunk.value.length;
    }
  } finally {
    await reader.cancel();
    bytes.fill(0);
  }
}
const explain = (error: unknown) => error instanceof Error ? error.message : 'The USB operation failed.';
const compatiblePort = (port: SerialPort) => {
  const info = port.getInfo();
  return info.usbVendorId === filter.usbVendorId && info.usbProductId === filter.usbProductId;
};
const provision = async () => {
  const {bytes,headers} = await localFile('./identity',identitySize,{
    method:'POST',headers:{'X-Advatek-Installer':'stock-103'},
  });
  if (await digest(bytes) !== headers.get('X-Identity-SHA256')) {
    bytes.fill(0);
    throw Error('The generated identity failed transfer verification.');
  }
  return {bytes,md5:headers.get('X-Identity-MD5') ?? ''};
};

if (!isSecureContext || typeof navigator.serial?.requestPort !== 'function') {
  show('Use desktop Edge or Chrome and open the localhost address from the USB launcher.');
} else {
  try {
    const load = (file: string,max: number) => localFile(file,max).then(result=>result.bytes);
    const json = (file: string) => load(file,8192).then(bytes=>JSON.parse(new TextDecoder().decode(bytes)) as unknown);
    const [release,policy,boot,table,app] = await Promise.all([
      json('./release.json'),json('./stock.json'),load('./bootloader.bin',0x8000),load('./partitions.bin',0x1000),
      load('./app.bin',5*1024*1024),
    ]);
    const plan = await prepare(release,policy,boot,table,app);
    const approved = parseRelease(release);
    ready.addEventListener('change',controls);
    connect.addEventListener('click',async()=>{
      if (!ready.checked || busy || session || finished) return;
      busy = true;
      controls();
      try {
        const granted = (await navigator.serial.getPorts()).filter(compatiblePort);
        const port = granted.length === 1 ? granted[0] : await navigator.serial.requestPort({filters:[filter]});
        if (!compatiblePort(port)) throw Error('Select the native Espressif USB port.');
        const link = new Transport(port);
        const connection = watchUsb(link, () => {
          ready.checked = false;
          recoveryInspection = device = null;
          if (!busy && !finished) {
            show('USB disconnected. Select Disconnect, reconnect the panel and check again.');
            controls();
          }
        });
        session = connection;
        const loader = new ESPLoader({transport:link,baudrate:460800});
        show(recoveryMode ? 'Checking the first boot and installed signed app…' : 'Checking the hardware and original Portworld flash…');
        await loader.main();
        const security = await loader.getSecurityInfo();
        const candidate: StockDevice & Device = {
          chipId:security.chipId ?? 0,
          flashSize:await loader.detectFlashSize(),
          flashId:await loader.readFlashId(),
          locked:!loader.IS_STUB || loader.secureDownloadMode || security.flags !== 0 ||
            security.flashCryptCnt !== 0 || !['0,0,0,0,0,0,0','0,0,0,0,0,0,12'].includes(security.keyPurposes.join(',')),
          mac:await loader.chip.readMac(loader),
          read:(address,size)=>loader.readFlash(address,size),
          md5:async(address,size)=>(await loader.flashMd5sum(address,size)).toLowerCase(),
          write:async(address,bytes)=>{
            if (connection.disconnected) throw Error('USB disconnected.');
            await loader.writeFlash({fileArray:[{address,data:bytes}],flashMode:'keep',
              flashFreq:'keep',flashSize:'keep',eraseAll:false,compress:true});
          },
        };
        if (recoveryMode) recoveryInspection = await inspectMissingRecovery(candidate,approved);
        else await checkStock(candidate,plan);
        if (connection.disconnected) throw Error('USB disconnected. Reconnect the panel and check again.');
        device = candidate;
        show(recoveryMode
          ? 'Release 103 started successfully. Select Save firmware copy, then wait for verification.'
          : 'Stock Portworld verified. Install will generate a new identity and start with a blank configuration.');
      } catch (error) {
        ready.checked = false;
        show(explain(error));
        await close().catch(()=>undefined);
      } finally {
        busy = false;
        controls();
      }
    });
    install.addEventListener('click',async()=>{
      if (!device || busy || finished || !ready.checked) return;
      const target = device;
      const checked = recoveryInspection;
      finished = true;
      controls();
      await runUsbWrite(async () => {
        if (recoveryMode) {
          if (!checked) throw Error('Reconnect and check the confirmed panel before continuing.');
          await seedRecovery(target,approved,app,checked,show);
        } else {
          await installStock(target,plan,provision,show);
          recoverySetup.textContent = 'Continue to step 2 after restart';
          recoverySetup.hidden = false;
        }
      }, close, show, recoveryMode
        ? 'Firmware copy verified. After restart, check Firmware before setting up cues.'
        : 'Release 103 verified. Unplug USB and restart the panel. When Device setup appears, continue to step 2 below.',
        'Stop and use the recovery instructions before attempting another write.',recoveryMode ? showPanelSetup : undefined);
    });
    disconnect.addEventListener('click',async()=>{
      if (busy || finished) return;
      busy = true;
      controls();
      try {await close(); show('USB closed. Power-cycle the panel if necessary.');}
      catch (error) {show(explain(error));}
      finally {busy = false; controls();}
    });
    show(recoveryMode
      ? 'Reconnect the same 395HSD panel over USB after Device setup appears.'
      : 'Confirm the exact panel model and USB-only connection, then check the stock panel.');
    controls();
  } catch (error) {
    show(explain(error));
  }
}
