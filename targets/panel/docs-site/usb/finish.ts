// Report flash verification before waiting for Web Serial to release its
// streams. A failed or stalled port close says nothing about the written app.
// Both callers retire the install button before starting this single attempt.
export async function runUsbWrite(write: () => Promise<void>, close: () => Promise<void>,
    show: (message: string) => void, verified: string, recovery: string, onVerified?: () => void): Promise<void> {
  let result = verified;
  let complete = false;
  try {
    await write();
    complete = true;
  } catch (error) {
    const detail = error instanceof Error ? error.message.trim() : '';
    result = ['Installation not verified.', recovery, detail].filter(Boolean).join('\n');
  }
  try {
    show(result);
    if (complete) onVerified?.();
  } finally {
    // Even a rendering error must release the port for setup or recovery.
    try {
      await close();
    } catch {
      show(result + '\nThe browser could not close the USB port.');
    }
  }
}

// Only a final verified write can replace the USB controls. Factory step one
// must keep its restart instructions and link to the second USB operation.
export function showPanelSetup() {
  const status = document.querySelector<HTMLElement>('#status')!;
  const setup = document.createElement('section');
  setup.id = 'panel-setup';
  setup.innerHTML = `<h2 tabindex="-1">Connect your Touch Panel</h2>
    <ol>
      <li>Unplug USB. Reconnect power and Ethernet on the same network as your computer and PixLites.</li>
      <li>Open the http:// address shown on <strong>Device setup</strong>. On a configured panel, find it under <strong>More &gt; Configure in browser</strong>.</li>
      <li>Use your saved web code. On a new panel, tap <strong>Web access code</strong> to see the initial code, then change it after signing in.</li>
      <li>Check Firmware, then open PixLites to add or verify your controllers.</li>
    </ol>
    <a href="./setup.html" target="_blank" rel="noopener noreferrer">Touch Panel setup manual</a>`;
  const main = document.querySelector('main')!;
  const references = main.querySelector('a[href="./licenses/esptool-js.txt"]')?.closest('p');
  main.replaceChildren(status,setup);
  if (references) main.append(references);
  setup.querySelector('h2')!.focus();
}
