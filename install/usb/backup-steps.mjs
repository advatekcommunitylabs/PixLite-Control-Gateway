import { adapter, BackupError, readBackup, saveBackup, size } from './sonoff-backup.mjs'

// Time only verified blocks, excluding the initial handshake and checksum.
// A slow or backgrounded tab can change speed considerably during a read.
// Use the median time per byte over the latest MiB so one long pause
// does not inflate the countdown for every remaining block.
export function readProgress() {
  const samples = []
  return (bytes, now) => {
    if (bytes === size) return '100% read. Checking all 16 MiB against the dongle...'
    const percent = Math.floor(100 * bytes / size)
    const amount = (bytes / 1048576).toFixed(1)
    const label = percent + '% read (' + amount + ' of 16 MiB)'
    samples.push({bytes, now})
    while (samples.length > 1 && bytes - samples[1].bytes >= 1048576) samples.shift()
    const first = samples[0]
    const elapsed = now - first.now
    if (bytes - first.bytes < 1048576 || elapsed < 1000) return label + ', estimating time left...'
    const rates = samples.slice(1).map((sample, i) =>
      (sample.now - samples[i].now) / (sample.bytes - samples[i].bytes)
    ).sort((a, b) => a - b)
    const remaining = (size - bytes) * rates[Math.floor(rates.length / 2)]
    if (remaining < 60000) return label + ', less than a minute left'
    const minutes = Math.round(remaining / 60000)
    return label + ', about ' + minutes + (minutes === 1 ? ' minute left' : ' minutes left')
  }
}

// The verified state is deliberately limited to this tab and this connection.
// Do not persist flash bytes, file handles or the selected port in web storage.
export function backupSteps(root, status, onChange) {
  const section = root.querySelector('[data-backup]')
  const heading = section.querySelector('h2')
  const initialHeading = heading.textContent
  const start = section.querySelector('[data-read]')
  const save = section.querySelector('[data-save]')
  const meter = section.querySelector('progress')
  const note = section.querySelector('[data-note]')
  const counter = section.querySelector('[data-counter]')
  const label = section.querySelector('[data-label]')
  const confirmation = root.querySelector('[data-confirm]')
  const install = confirmation.closest('label')
  let session, snapshot, verified, busy = false

  // Advance only after the file is verified and the installer reports Done.
  // The read-only test never offers an installation step.
  const stages = root.querySelector('[data-stages]')
  // The shared installer has a board sidebar. Standalone builds keep
  // the same progress list inline, with one source of step state.
  if (stages) root.closest('#flash')?.querySelector('.flash-device')?.append(stages)
  function stage(index) {
    if (!stages || section.hasAttribute('data-read-only')) return
    stages.hidden = false
    stages.querySelector('[aria-current]')?.removeAttribute('aria-current')
    stages.children[index].setAttribute('aria-current', 'step')
  }
  stage(0)

  // Warn on accidental navigation only while a read or unsaved copy is at risk.
  function warnBeforeLeaving(event) {
    event.preventDefault()
    event.returnValue = true
  }

  function discard() {
    window.removeEventListener('beforeunload', warnBeforeLeaving)
    counter.hidden = true
    snapshot?.bytes.fill(0)
    snapshot = undefined
  }

  function reset(message) {
    session?.controller.abort()
    session = verified = undefined
    discard()
    heading.textContent = initialHeading
    confirmation.checked = false
    confirmation.disabled = install.hidden = save.hidden = meter.hidden = true
    start.hidden = false
    label.disabled = false
    start.disabled = busy || !label.checked
    stage(0)
    note.dataset.tone = 'error'
    note.textContent = message
    onChange()
  }

  label.onchange = () => { start.disabled = !label.checked || busy }
  label.checked = false
  label.disabled = false
  start.onclick = async () => {
    if (busy || session || !label.checked) return
    delete note.dataset.tone
    busy = label.disabled = start.disabled = true
    const controller = new AbortController()
    const current = session = { controller }
    try {
      current.port = await navigator.serial.requestPort({filters:[adapter]})
      const { signal } = controller
      signal.throwIfAborted()
      current.port.addEventListener('disconnect', () => {
        reset(verified
          ? 'USB disconnected. Your saved backup is safe. Reconnect and repeat the check to install on this dongle.'
          : 'USB disconnected. Reconnect this dongle and start a new backup.')
      }, { once:true, signal })
      window.addEventListener('beforeunload', warnBeforeLeaving)
      start.hidden = true
      note.textContent = 'Checking your Dongle-M. It will restart briefly.'
      // A native indeterminate bar loops. Only show measured progress, and
      // keep it full until the user has saved and verified the file.
      heading.textContent = 'Reading your Dongle-M'
      meter.value = 0
      meter.hidden = false
      const driver = await import('./backup-driver.mjs')
      const progress = readProgress()
      const result = await readBackup(current.port, driver, signal, bytes => {
        if (session !== current) return
        if (counter.hidden) {
          note.textContent = 'Keep USB connected and this tab visible.'
          counter.hidden = false
        }
        meter.value = bytes
        counter.textContent = progress(bytes, performance.now())
      })
      if (current !== session) { result.bytes.fill(0); return }
      snapshot = result
      heading.textContent = 'Ready to save'
      counter.textContent = '100% read and checked. File not saved yet.'
      note.textContent = (snapshot.kind === 'gateway' ?
        'Gateway is already installed. This saves its current state. Keep your original SONOFF copy separately.' :
        'SONOFF firmware detected.') +
        ' Save it in a private folder on this computer. It may contain passwords.'
      save.hidden = false
      save.focus()
    } catch (error) {
      if (session === current) reset(error instanceof BackupError ? error.message :
        error.name === 'NotFoundError' ? 'No port selected. Choose Silicon Labs CP210x to start.' :
        'Could not finish reading. Close other USB tools, check your data cable and try again. Nothing was installed.')
    } finally {
      busy = false
      if (!session) start.disabled = !label.checked
    }
  }

  save.onclick = async () => {
    if (!snapshot || busy || !session) return
    delete note.dataset.tone
    busy = save.disabled = true
    const current = session
    const backup = snapshot
    try {
      const stamp = new Date().toISOString().replace(/[:.]/g, '-')
      const handle = await window.showSaveFilePicker({
        suggestedName: 'Dongle-M-' + backup.kind + '-' + backup.suffix + '-' + stamp + '.bin',
        types: [{description:'Private ESP32 recovery copy', accept:{'application/octet-stream':['.bin']}}],
      })
      if (current !== session) return
      counter.textContent = '100% read and checked.'
      note.textContent = 'Saving and checking the file on your computer...'
      await saveBackup(handle, backup)
      if (current !== session) return
      verified = current.port
      heading.textContent = 'Backup complete'
      note.dataset.tone = 'success'
      note.textContent = 'Saved and verified 16 MiB | ' + handle.name
      if (backup.kind === 'gateway') note.textContent += ' | Current Gateway copy only. Keep your original SONOFF backup.'
      discard()
      save.hidden = meter.hidden = true
      if (section.hasAttribute('data-read-only')) {
        status.textContent = 'Backup test complete. USB released. Installation is disabled.'
        return
      }
      stage(1)
      install.hidden = confirmation.disabled = false
      confirmation.focus()
    } catch (error) {
      if (current !== session) return
      counter.textContent = '100% read and checked. Save again to continue.'
      note.dataset.tone = error.name === 'AbortError' ? 'warning' : 'error'
      note.textContent = error instanceof BackupError ? error.message :
        error.name === 'AbortError' ? 'Save cancelled. Choose Save backup to continue.' :
        'Could not verify the saved file. Choose a new file in a writable folder.'
    } finally {
      busy = save.disabled = false
      if (!session) start.disabled = !label.checked
    }
  }
  window.addEventListener('pagehide', () => reset('Start a fresh backup to continue.'))
  return {
    get port() { return verified },
    finish() {
      stage(2)
      session?.controller.abort()
      session = verified = undefined
      discard()
    },
  }
}

// Open the standard ESP Web Tools dialog on the backed-up SerialPort.
// A second device picker would allow installing on a different board.
export async function openInstaller(backup, manifest, button, status) {
  const port = backup.port
  if (!port || button.disabled) return
  button.disabled = true
  try {
    await port.open({baudRate:115200, bufferSize:8192})
    if (port !== backup.port) { await port.close(); return }
    const dialog = document.createElement('ewt-install-dialog')
    dialog.port = port
    dialog.manifestPath = manifest
    dialog.addEventListener('closed', async () => {
      try { await port.close() } catch { /* Device already unplugged. */ }
      button.disabled = false
    }, {once:true})
    document.body.appendChild(dialog)
  } catch {
    status.dataset.tone = 'error'
    status.textContent = 'Could not reopen the backed-up dongle. Close other USB tools and try again.'
    button.disabled = false
  }
}
