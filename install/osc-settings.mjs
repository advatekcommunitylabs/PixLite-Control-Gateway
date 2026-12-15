export const defaultOscPort = 9000

export function oscAddress(slot) {
  return `/pixlite/cue/${slot}`
}

export function validIpv4(sender) {
  const octets = sender.split('.')
  return octets.length === 4 && sender !== '0.0.0.0' &&
    octets.every(octet => /^(0|[1-9][0-9]{0,2})$/.test(octet) && Number(octet) <= 255)
}

export function validOscPort(port, minimum) {
  return Number.isInteger(port) && port >= minimum && port <= 65535
}
