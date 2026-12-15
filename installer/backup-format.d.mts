export function isConfigurationBackup(value: unknown): value is Record<string, unknown>;
export function createConfigurationBackup<T extends object>(boardId: string, settings: T): {
  format: 'pixlite-gateway-config';
  version: 1;
  device: { boardId: string };
  settings: T;
};
export function configurationSettings(value: unknown, boardIds: readonly string[]): {
  boardId: string;
  settings: Record<string, unknown>;
};
