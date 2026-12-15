import type Model from './model.ts';
import type { Snapshot } from './types.ts';
declare global {
  const __HOST_PREVIEW__: boolean;
  const __PANEL_PROFILE__: boolean;
  interface Window {
    TouchMockModel: typeof Model;
    PanelIcons: Record<string, string>;
    TouchMock?: { snapshot(): Snapshot };
  }
}
export {};
