const format = 'pixlite-gateway-config'

function record(value) {
  return value !== null && typeof value === 'object' && !Array.isArray(value)
}

export function isConfigurationBackup(value) {
  return record(value) && value.format === format
}

export function createConfigurationBackup(boardId, settings) {
  return { format, version: 1, device: { boardId }, settings }
}

export function configurationSettings(value, boardIds) {
  if (!isConfigurationBackup(value) || value.version !== 1 || !record(value.device) ||
      !boardIds.includes(value.device.boardId) || !record(value.settings)) {
    throw new Error('Choose a supported configuration backup for this device.')
  }
  return { boardId: value.device.boardId, settings: value.settings }
}
