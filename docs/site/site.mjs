const print = document.querySelector('[data-print]')
if (print) {
  print.hidden = false
  print.addEventListener('click', () => window.print())
}

// Use the generator's existing anchors. Without scripts the whole guide
// remains readable and its deep links still work.
const sections = document.querySelectorAll('.guide h2[id]')
if (sections.length > 2) {
  const index = document.createElement('details')
  index.className = 'guide-index'
  const wide = matchMedia('(min-width:62rem)')
  index.open = wide.matches
  wide.addEventListener('change', () => { index.open = wide.matches })
  const title = document.createElement('summary')
  title.textContent = 'On this page'
  index.append(title)
  for (const heading of sections) {
    const link = document.createElement('a')
    link.textContent = heading.textContent
    link.href = '#' + heading.id
    index.append(link)
  }
  document.querySelector('.guide').before(index)
}
