import {dongleM,ids,release,checkedParts,webManifest} from './policy.mjs';
for(const root of document.querySelectorAll('[data-browser-installer]')) void initialize(root);

export async function initialize(root,fixedBoard=root.dataset.browserInstaller){
 const isDongle=fixedBoard===dongleM;
 root.innerHTML=`${fixedBoard?'':'<h2>Browser USB installer</h2>'}
 <p data-board-advice>Check the exact model label before connecting. Several boards use the same ESP chip.</p>
 <label>Hardware <select data-board><option value="">Choose hardware</option></select></label>
 <p data-model></p>
 ${isDongle?'<ol data-stages aria-label="Installation progress" hidden><li>Back up</li><li>Install</li><li>Set up</li></ol>':''}
 <p data-status role="status">Loading installation options...</p>
 <div data-install-steps hidden>
 ${isDongle?`<section data-backup>
   <h2>Back up your Dongle-M</h2>
   <p data-preflight><strong>Allow 10 to 15 minutes for the backup.</strong> Installation takes a few more minutes.</p>
   <ol class="steps" data-preflight>
     <li>Match the model and SKU on the label. Unplug Ethernet (PoE).</li>
     <li>Connect the USB data cable directly. Close other serial tools.</li>
     <li>Choose <strong>Silicon Labs CP210x</strong> when prompted. Keep this tab visible and your computer awake.</li>
   </ol>
   <label><input type="checkbox" data-label disabled> I checked the MG24 label and disconnected Ethernet.</label>
   <progress aria-label="USB backup progress" max="16777216" hidden></progress>
   <p data-counter hidden></p>
   <p role="status" data-note>The 16 MiB backup stays on this computer. You choose where to save it.</p>
   <div class="backup-actions">
     <button type="button" class="primary" data-read disabled>Connect and back up</button>
     <button type="button" class="primary" data-save hidden>Save backup</button>
   </div>
   <p><a data-backup-guide target="_blank" rel="noopener" href="https://dongle.sonoff.tech/guide/dongle-m/running-tasmota-firmware-on-dongle-m/">About recovery copies</a></p>
 </section>`:''}
 <label ${isDongle?'hidden':''}><input type="checkbox" data-confirm disabled> ${isDongle?
   'I have my original SONOFF backup. I understand installing Gateway replaces ESP32 settings and may clear pairings.':
   'I checked the board label and saved a redacted backup if already configured.'}</label>
 ${isDongle?'':'<p>Keep field contacts and controller Ethernet disconnected while installing. Close Arduino Serial Monitor first. Installation choices can erase settings.</p>'}</div>
 <div data-connect></div><p data-arduino><a href="flashing-with-arduino.html">Use Arduino IDE instead</a></p>`;
 const select=root.querySelector('[data-board]'),status=root.querySelector('[data-status]'),confirm=root.querySelector('[data-confirm]'),connect=root.querySelector('[data-connect]');
 if(isDongle&&root.dataset.dongleManual)root.querySelector('[data-backup-guide]').href=root.dataset.dongleManual+'#before-you-install';
 if(fixedBoard){
  // The gateway card already identifies the exact board and carries its fallback.
  select.closest('label').hidden=true;
  root.querySelector('[data-model]').hidden=true;
  root.querySelector('[data-board-advice]').hidden=true;
  root.querySelector('[data-arduino]').hidden=true;
 }
 let boards=[],epoch=0,urls=[],installEvents,backup,openInstaller;
 const clear=()=>{installEvents?.abort();connect.replaceChildren();for(const url of urls)URL.revokeObjectURL(url);urls=[];};
 const error=()=>{status.dataset.tone='error';status.textContent=isDongle?'The installer could not load or verify its files. Nothing was written. Check your connection and reload this page. If it happens again, stop and try later.':
  'The browser installer is unavailable. Use the Arduino guide.';};
 const available=()=>window.isSecureContext&&('serial'in navigator||'usb'in navigator);
 const prepare=async()=>{
  delete status.dataset.tone;
  const current=++epoch;clear();const board=boards.find(b=>b.id===select.value);
  root.querySelector('[data-model]').textContent=board?.name??'';
  if(!board){status.textContent='Choose your hardware. Arduino IDE remains available as the fallback.';return;}status.textContent=board.message??'Ready to prepare the selected installation.';
  if(board.status!=='qualified')return;
  if(isDongle){
   // The CP210x uses Web Serial. WebUSB alone cannot offer the required port picker.
   if(!window.isSecureContext||!navigator.serial?.requestPort){
    root.querySelector('[data-backup]').hidden=true;
    confirm.disabled=true;
    status.textContent='USB serial is unavailable here. Open this page over HTTPS in desktop Chrome or Edge.';
    return;
   }
   if(typeof window.showSaveFilePicker!=='function'){
    root.querySelector('[data-backup]').hidden=true;
    status.textContent='Saving a local recovery file requires desktop Chrome or Edge. Open this page in its own tab.';
    return;
   }
   if(!backup){
    let steps;
    try{steps=await import('./backup-steps.mjs');}catch{error();return;}
    openInstaller=steps.openInstaller;
    backup=steps.backupSteps(root,status,()=>void prepare());
   }
   // Keep setup within reach before a factory install replaces settings.
   status.textContent='';
   if(!backup.port){
    const setup=document.createElement('a');
    setup.href=new URL('../setup.html',import.meta.url).href;
    setup.textContent='Set up an installed Dongle-M';
    status.append('Already running Gateway? ',setup);
   }
   if(!backup.port)return;
  }
  if(!confirm.checked)return;
  if(!available()){status.textContent='Use a browser with USB serial support over HTTPS or localhost.';return;}
  try{
   const path=new URL('./releases/'+board.id+'/release.json',import.meta.url);
   const response=await fetch(path,{credentials:'omit',redirect:'error'});if(!response.ok)throw Error();
   const value=release(await response.json(),board.id);status.textContent='Checking firmware downloads...';
   const parts=await checkedParts(value,path);if(current!==epoch)return;
   for(const part of parts)urls.push(URL.createObjectURL(new Blob([part.bytes],{type:'application/octet-stream'})));
   const manifest=webManifest(value,urls);
   const manifestURL=URL.createObjectURL(new Blob([JSON.stringify(manifest)],{type:'application/json'}));urls.push(manifestURL);
   if(!isDongle&&!customElements.get('esp-web-install-button'))await import('./esp-web-tools/install-button.js');
   if(current!==epoch)return;
   const button=document.createElement(isDongle?'div':'esp-web-install-button');button.setAttribute('manifest',manifestURL);
   const activate=document.createElement('button');activate.slot='activate';activate.className='button primary';activate.textContent='Connect and install '+value.version;activate.type='button';button.append(activate);connect.append(button);
   if(isDongle){
    const title=document.createElement('h2');
    title.textContent='Install Gateway';
    const advice=document.createElement('p');
    advice.textContent='Allow a few minutes. Leave whole-chip erase unchecked and keep USB connected until you select Done.';
    button.prepend(title,advice);
    activate.textContent='Install Gateway '+value.version;
    activate.onclick=()=>void openInstaller(backup,manifestURL,activate,status);
   }
   const finish=event=>{
    if(event.detail!==manifestURL||event.target.localName!=='ewt-install-dialog')return;
    document.removeEventListener('pixlite-install-finished',finish);
    event.target.addEventListener('closed',()=>{
     if(current!==epoch)return;
     const next=document.createElement('a');next.className='button primary';
     next.textContent=isDongle?'Continue to Dongle-M setup':'Open Contact Trigger setup guide';
     next.href=isDongle?new URL('../setup.html',import.meta.url).href:fixedBoard?
      'https://advatekcommunitylabs.github.io/PixLite-Mk3-Contact-Trigger/user-guide.html':'user-guide.html';
     status.dataset.tone='success';
     status.textContent=isDongle?'Installation complete. Backup saved and verified. Keep the file private for this Dongle-M.':'Installation complete.';
     const setup=document.createElement('section');
     setup.setAttribute('data-after-install','');
     const heading=document.createElement('h3');
     heading.textContent=isDongle?'Connect your Dongle-M':'Connect your Contact Trigger';
     const steps=document.createElement('ol');
     const instructions=isDongle?[
      'Leave USB connected and reconnect Ethernet to the PixLite network.',
      'Choose Continue to Dongle-M setup, then Connect USB. Select the Silicon Labs CP210x port.',
      'Set Site time and choose your PixLite. To configure over Ethernet, set a password under Ethernet workspace and select Enable Ethernet access.',
      'Open the IP link shown there from the same trusted network. Sign in as admin with the password you just set.',
     ]:[
      'Connect the board and computer to the same Ethernet network as your PixLite.',
      'If the name does not resolve, use the Device IP shown in the USB serial log at 115200 baud.',
      'Check Status, then open PixLite Mk3 controllers and discover your controller.',
      board.id==='waveshare-esp32-s3-eth-8di-8ro'?'Match the isolated input number to its terminal label before assigning an action.':
       'Match the input to its GPIO pin before assigning an action.',
     ];
     for(const text of instructions){
      const item=document.createElement('li');item.textContent=text;steps.append(item);
     }
     if(!isDongle){
      const address=document.createElement('a');
      address.href='http://advatrigger.local/';address.textContent=address.href;
      address.target='_blank';address.rel='noopener noreferrer';
      steps.children[1].prepend('Open ',address,'. ');
     }
     setup.append(heading,steps,next);
     if(isDongle){
      // Only the full Gateway site ships a separate, local user manual.
      const manual=root.dataset.dongleManual;
      if(manual){
       const link=document.createElement('a');link.textContent='Dongle-M user manual';
       link.href=manual;link.target='_blank';link.rel='noopener noreferrer';
       setup.append(' ',link);
      }
     }else{
      next.target='_blank';next.rel='noopener noreferrer';
     }
     root.querySelector('[data-install-steps]').hidden=true;
     const help=document.createElement('details');
     const summary=document.createElement('summary');summary.textContent='Troubleshooting';
     activate.textContent='Reconnect for logs or recovery';
     if(isDongle){
      backup.finish();
      connect.replaceChildren(setup);
     }else{
      help.append(summary,button);connect.replaceChildren(setup,help);
     }
     requestAnimationFrame(()=>next.focus());
    },{once:true});
   };
   installEvents=new AbortController();
   document.addEventListener('pixlite-install-finished',finish,{signal:installEvents.signal});
   status.textContent=isDongle?'Firmware files checked. Ready to install on the same Dongle-M.':'Firmware files checked. Connect only the selected board. After installation, verify its version and web interface.';
  }catch{if(current===epoch){clear();error();}}
 };
 select.addEventListener('change',()=>{
   const qualified=boards.some(board=>board.id===select.value&&board.status==='qualified');
   confirm.checked=false;
   confirm.disabled=isDongle||!qualified;
   root.querySelector('[data-install-steps]').hidden=!qualified;
   void prepare();
 });
 confirm.addEventListener('change',()=>void prepare());
 window.addEventListener('pagehide',()=>{++epoch;clear();});
 try{
  const response=await fetch(new URL('./catalog.json',import.meta.url),{credentials:'omit',redirect:'error'});if(!response.ok)throw Error();
  const catalog=await response.json();if(catalog.schemaVersion!==1||!Array.isArray(catalog.boards)||catalog.boards.length!==ids.size||new Set(catalog.boards.map(board=>board.id)).size!==ids.size)throw Error();
  if(catalog.boards.some(board=>!ids.has(board.id)||typeof board.name!=='string'||!['pending','qualified'].includes(board.status)))throw Error();
  boards=catalog.boards.filter(board=>fixedBoard?board.id===fixedBoard:board.id!==dongleM);
  for(const board of boards){
   const option=document.createElement('option');option.value=board.id;option.textContent=board.name;select.append(option);}
  if(fixedBoard){
   if(!ids.has(fixedBoard))throw Error();
   select.value=fixedBoard;
   select.dispatchEvent(new Event('change'));
  }else status.textContent='Choose your hardware. Arduino IDE remains available as the fallback.';
 }catch{error();}
}
