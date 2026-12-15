type Target = 'contact' | 'panel' | 'sonoff';

export function boardSources(id: string, target: Target): {
  board: { target: Target; modules: string[]; installer: 'panel-usb' | 'esp-web-tools' };
  files: string[];
};
export function gatewayRelease(): Promise<{ version: string; packageVersion: string }>;
