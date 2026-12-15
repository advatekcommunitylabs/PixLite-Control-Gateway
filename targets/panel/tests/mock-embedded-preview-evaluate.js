/* Disposable embedded production build, initialized with the example profile.
   Uses DOM and storage only; no host snapshot API or Simulator is available. */
async () => {
  const checks=[],check=(name,ok)=>{if(!ok)throw Error(name);checks.push(name)};
  const wait=async f=>{for(let i=0;i<400;i++){if(f())return;await new Promise(r=>setTimeout(r,20))}throw Error('Embedded preview timeout')};
  const click=s=>{const e=document.querySelector(s);if(!e||e.disabled)throw Error('Unavailable '+s);e.click()};
  try{
    const input=document.querySelector('#admin-login');input.value='0000';input.dispatchEvent(new Event('input',{bubbles:true}));click('#web-access [data-action="admin-login"]');
    await wait(()=>document.body.dataset.authorized==='true');
    check('The embedded preview has no Simulator or host snapshot',!window.TouchMock&&!document.querySelector('a[href*="simulator"]'));
    const saved=localStorage.getItem('advatek-touch-offline-mock-v1');
    click('[data-action="section"][data-id="firmware"]');
    const transfer=new DataTransfer();transfer.items.add(new File([new Uint8Array([1,2,3,4])],'example.bin'));
    const file=document.querySelector('input[type="file"][accept*=".bin"]');file.files=transfer.files;file.dispatchEvent(new Event('change',{bubbles:true}));
    await wait(()=>!document.querySelector('[data-action="firmware-start"]').disabled);
    click('[data-action="firmware-start"]');
    await wait(()=>document.querySelector('[data-section="firmware"]').textContent.includes('Preview complete'));
    check('The standalone preview completes without unavailable Simulator controls',!document.querySelector('[data-action="firmware-start"]').disabled&&!document.querySelector('[data-action="firmware-confirm"]'));
    click('[data-action="section"][data-id="controls"]');
    check('Output controls are available after the preview update',!document.querySelector('[data-section="controls"] [data-action="colour-apply"]').disabled);
    check('The preview update preserves saved settings',localStorage.getItem('advatek-touch-offline-mock-v1')===saved);
    check('Engineering details remain outside the embedded interface',!/SHA-256|flash layout|Server authentication/.test(document.querySelector('main').textContent));
    return {passed:checks.length,checks};
  }catch(error){return {passed:checks.length,checks,error:error.message}}
}
