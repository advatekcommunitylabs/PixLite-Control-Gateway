// Both workspaces use these controls. The adapter supplies translated labels
// and an option renderer that escapes dynamic values (including filenames).
export function cueSelect(field, label, options) {
  return '<label>' + label + '<select data-field="profile-playback-' + field + '">' + options + '</select></label>'
}

// A controller is selected by MAC. IPs and names can change independently.
// Both targets pass their escaped option renderer, including for user names.
export function cueTargetLabel(c) {
  return (c.name || c.model || c.mac) + ' (' + c.ip + ')'
}

// Keep missing targets selected so opening an old row never assigns it to
// the first controller in the new roster. Each editor handles repair locally.
export function cueTargetOptions(controllers, selected, option, missing) {
  const retained = selected && missing && !controllers.some(c => c.mac === selected)
    ? option(selected, missing, selected) : ''
  return retained + controllers.map(c => option(c.mac, cueTargetLabel(c), selected)).join('')
}

export function cueFileName(name) {
  return name.replace(/\.(scn|pl)$/i, '')
}

export function cueActionSelect(prefix, kind, option, labels) {
  const [title, file, live, blank, colour, intensity] = labels
  return cueSelect(prefix+'kind', title,
    option('file',file,kind) + option('live',live,kind) + option('blank',blank,kind) +
    (colour ? option('colour',colour,kind) : '') + (intensity ? option('intensity',intensity,kind) : ''))
}

export function cueRepeatSelect(prefix, loop, option, labels) {
  const mode = loop ? 'loop' : 'once'
  return cueSelect(prefix+'repeat', labels[0],
    option('loop',labels[1],mode) + option('once',labels[2],mode))
}

// A missing file must remain visible while the catalogue is loading. Never
// change a saved cue to the first available scene just by opening the editor.
export function cueMediaOptions(files, selected, option, placeholder, savedLabel, label) {
  const retained = selected && !files.includes(selected) ? option(selected,savedLabel(selected),selected) : ''
  return option('',placeholder,selected) + retained + files.map(file => option(file,label(file),selected)).join('')
}

// Compare the full raw media name, including its extension. Never infer
// identity from a display label, list position or a different controller.
export function cueMediaMatch(file, files) {
  if (!files) return 'unavailable'
  const matches = files.filter(name => name === file)
  return !matches.length ? 'missing' : matches.length > 1 ? 'duplicate' : ''
}

export function cueCopySettings(source, destination, selected, files) {
  const action = {...destination}
  if (action.intensity) action.intensity = {...action.intensity}
  let skipped = ''
  if (selected.playback) {
    if (source.kind === 'file') skipped = cueMediaMatch(source.file, files)
    if (!skipped) {
      action.kind = source.kind
      delete action.file
      delete action.loop
      if (source.kind === 'file') {
        action.file = source.file
        action.loop = source.loop
      }
      if (source.kind === 'intensity') delete action.fadeMs
    }
  }
  if (selected.intensity) {
    if (source.intensity) {
      const before = action.intensity
      action.intensity = {...source.intensity}
      if (action.intensity.kind === 'set' && !selected.fades)
        action.intensity.fadeMs = before?.fadeMs ?? 0
    } else delete action.intensity
  }
  if (selected.fades) {
    if (action.kind !== 'intensity' && source.kind !== 'intensity' && !skipped)
      action.fadeMs = source.fadeMs ?? 0
    if (action.intensity?.kind === 'set' && source.intensity?.kind === 'set')
      action.intensity.fadeMs = source.intensity.fadeMs ?? 0
  }
  // An intensity-only row with no override would do nothing. Never let
  // the select element silently invent a 100% override for that case.
  if (action.kind === 'intensity' && !action.intensity)
    return {action:destination,skipped:skipped || 'empty'}
  return {action,skipped}
}
