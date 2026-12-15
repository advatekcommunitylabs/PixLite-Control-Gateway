// Both transports supply saved state. A draft, connection or successful
// write alone cannot establish that any particular cue has run.
export function showProgress(list, steps, saved, pending) {
  list.replaceChildren()
  for (const [label, route, done] of steps) {
    const item = document.createElement('li')
    if (!route) {
      item.textContent = label
      list.append(item)
      continue
    }
    const link = document.createElement(route.startsWith('#') ? 'a' : 'button')
    if (link.tagName === 'A') link.href = route
    else {
      link.type = 'button'
      link.dataset.action = 'section'
      link.dataset.id = route
    }
    link.textContent = label
    item.append(link)
    if (done !== undefined) {
      const state = document.createElement('span')
      state.textContent = done ? saved : pending
      item.dataset.done = String(done)
      item.append(state)
    }
    list.append(item)
  }
}

export function actionDescription(cue) {
  if (!cue) return 'No action'
  const result = []
  if (cue.kind === 'file') result.push(`Play ${cue.file}${cue.loop ? ' on repeat' : ''}`)
  if (cue.kind === 'live') result.push('Return to Live')
  if (cue.kind === 'blank') result.push('Blank outputs')
  if (cue.fadeMs) result[result.length - 1] += ` over ${cue.fadeMs / 1000} s`
  if (cue.intensity?.kind === 'set') result.push(`Set pixel intensity to ${cue.intensity.percent}%${cue.intensity.fadeMs ? ` over ${cue.intensity.fadeMs / 1000} s` : ''}`)
  if (cue.intensity?.kind === 'release') result.push('Release intensity override')
  return result.join(', then ')
}
