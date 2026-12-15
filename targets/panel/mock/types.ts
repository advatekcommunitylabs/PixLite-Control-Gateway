/** Shared browser/configuration contracts. Untrusted JSON still passes runtime validation. */
export type Language = 'en-US' | 'fr' | 'es';
export type Command = 'scene' | 'playlist' | 'colour' | 'pixels' | 'aux' | 'blank' | 'live';
export type CueAction = Exclude<Command, 'pixels' | 'aux'>;
export type MediaType = 'scene' | 'playlist';
export type Output = 'pixels' | 'aux';
export type PixelType = 'RGB' | 'RGBW' | 'RGBWX';
export type ColourKind = PixelType | 'RGBCCT';
export type WhiteOrder = 'unassigned' | 'warm-cool' | 'cool-warm';
export interface Confirmation { enabled: boolean; message: string }
export interface ConfirmationPolicy { enabled: boolean; message: string; mandatory?: boolean; generated?: boolean }
export interface Palette { schemaVersion: number; name: string; accent: string; colors: {name: string; value: string}[] }
export interface Appearance {
  image: string; imageUse: string; fit: string; wakeEnabled: boolean; wakeTitle: string;
  buttonText: string; buttonIcon: string; buttonColor: string; buttonPosition: string; tapAnywhere: boolean;
}
export interface Display {
  language?: Language; brightness: number; idle: number; home: string;
  colourPresets?: import('./colour-presets.ts').ColourPresets;
  colourPageEnabled?: boolean; powerPageEnabled?: boolean;
  appearance: Appearance; lock: { enabled: boolean; autoLock: number };
}
export interface Target { id: string; name: string; model: string; ip: string; whiteOrder?: WhiteOrder }
export interface Group { id: string; name: string; members: string[] }
export interface ColourCue { hex: string; type: PixelType; kind: ColourKind; whites: number[] }
export interface PanelCueColour { pixelType: string; channels: 3 | 4 | 5; whiteMode: 'raw' | 'warm-cool'; values: number[]; colorRes?: '8Bit' | '16Bit'; rgbLevel?: number }
export interface PanelCuePlayback { mac: string; file: string; loop: boolean; kind?: 'file' | 'live' | 'blank' | 'colour'; colour?: PanelCueColour | null }
export interface PanelGroupPlayback {
  group: string; kind: 'file' | 'live' | 'blank' | 'colour'; loop: boolean;
  mediaType: MediaType | null; files: {mac: string; file: string}[] | null; colour: PanelCueColour | null;
}
export interface Cue {
  id: string; label: string; icon: string; action: CueAction; target: string;
  bindings: Record<string, string>; repeat: 'loop' | 'once'; accent: string;
  accentMode?: 'theme' | 'fixed'; confirmation?: Confirmation; visible?: boolean; colour?: ColourCue;
  confirmTouch?: boolean;
  panelPlayback?: PanelCuePlayback;
  panelGroupPlayback?: PanelGroupPlayback;
}
export interface CuePage { id: string; name: string; cues: Cue[] }
export type MediaInventory = Record<MediaType, string[]>;
export type MediaProtection = Record<string, Partial<Record<MediaType, Record<string, Confirmation>>>>;
export interface Protection { commands: Record<string, Confirmation>; media: MediaProtection }
export interface Visibility { commands: Record<string, boolean>; media: Record<string, Partial<MediaInventory>> }
export interface Config {
  schemaVersion: number; revision: number; targets: Target[]; groups: Group[]; pages: CuePage[];
  display: Display; protection: Protection; visibility: Visibility; palette: Palette;
}
export interface Ethernet { mode: 'dhcp' | 'static'; ip: string; mask: string; gateway: string; dns: string }
export type NetworkField = 'ip' | 'mask' | 'gateway' | 'dns';
export interface Network { uplink: 'ethernet'; hostname: string; ethernet: Ethernet }
export interface Backup { kind: 'advatek-touch-offline-mock'; config: Config; network: Network }
export interface Profile { pwrOut: boolean; pwrPixVolts: boolean; ports: number; fuse: 'physical' | 'electronic' | null }
export interface Telemetry {
  condition: string; stale: boolean; bankVolt: (number | null)[]; current: (number | null)[];
  voltage: (number | null)[] | null; states: string[]; fuseGood: (boolean | null)[]; temperature: number;
}
export interface DiagnosticSample {
  stale?: boolean;
  net?: { ipAddr?: string | null; netmask?: string | null; gateway?: string | null };
  dev?: { temp?: { current?: number | null }; cpu?: number | null };
  eth?: { extp?: { linkUp?: (boolean | null)[]; linkSpeed?: (number | null)[]; linkFullDup?: (boolean | null)[] } };
}
export interface RuntimeView {
  online?: boolean; offlineSince?: number | null; recoverySince?: number | null;
  colorType?: string; auxMode?: string; sdInserted?: boolean; catalogue?: MediaInventory;
}
export type RuntimeMap = Record<string, RuntimeView | undefined>;
export interface DeviceRuntime extends RuntimeView {
  online: boolean; offlineSince: number | null; recoverySince: number | null; connectionPhase: string;
  catalogue: MediaInventory; fixtureCatalogue: MediaInventory; sdInserted: boolean; mode: string;
  media: string; color: string | null; colorType: string; colorChannels: number[] | null;
  pixels: number; aux: number; auxMode: string; pixelsOverride: boolean; auxOverride: boolean;
  result: string; telemetry: Telemetry | null; diagnostics: DiagnosticSample | null; restarting: boolean; repeat?: string;
}
export interface ColourLayoutReady { available: true; type: PixelType; kind: ColourKind; labels: string[]; short: string[] }
export type ColourLayout = ColourLayoutReady | { available: false; reason: string; type?: undefined; kind?: undefined; labels?: undefined; short?: undefined };
export interface ColourRequest { type: PixelType; kind: ColourKind; colorRes: '8Bit'; valuesById: Record<string, number[]>; layoutsById: Record<string, Pick<ColourLayoutReady, 'type' | 'kind'>> }
export interface MonitorPort { port: number; state: string; severity: string; amps: number | null; volts: number | null; watts: number | null }
export type Monitoring = { supported: boolean; available: false; reason: string } | {
  supported: true; available: true; ports: MonitorPort[]; banks: (number | null)[];
  amps: number | null; watts: number | null; faults: number;
};
export interface FirmwareState {
  name: string; size: number; sha256: string; state: string; progress: number; running: boolean;
  awaitingBoot: boolean; loading: boolean; error: string; scenario: string; demo: boolean;
}
export interface PasscodeRecord { version: number; salt: string; hash: string }
export interface VirtualMetadata { name?: string; ip?: string }
export interface ActionResult { id: string; status: string; detail: string; name: string }
export interface ResultGroup { label: string; status: string; results: ActionResult[] }
export interface Activity { time: number; message: string }
export interface MediaRequest { type: MediaType; bindings: Record<string, string> }
export type ApplyAction = (runtime: DeviceRuntime, id: string) => void;
export type ProtectedArgs = [label: string, ids: string[], apply: ApplyAction, cueId: string, requiresStorage: boolean, mediaRequest: MediaRequest | null, protectionKey: string, cue: Cue | null, colourRequest: ColourRequest | null];
export interface PendingAction { args: ProtectedArgs; revision: number; expires: number; surface: string }
export interface PendingRestart { id: string; epoch: number; revision: number; expires: number }
export interface PanelModal {
  type: string; view?: string; pin?: string; error?: string; label?: string; message?: string;
  count?: number; targets?: string; page?: number | string; confirmAction?: string; id?: string;
  remaining?: number; value?: string; cue?: Cue; member?: number; field?: NetworkField;
  octet?: number; replaceOctet?: boolean;
  memberResults?: {model: string; address: string; file: string; outcome: string; action: string}[];
}
export interface PreviewProfile { saved: Backup | StoredProfile; draft?: Backup | StoredProfile }
export interface StoredProfile extends Omit<Backup, 'network'> {
  network: Omit<Network, 'uplink'> & {uplink: string; wifi?: unknown}; theme?: string;
  passcode?: PasscodeRecord | null; adminPasscode?: PasscodeRecord | null;
  adminInitial?: boolean; initialAdminCode?: string;
}
export interface PreviewRuntime {
  origin: number; values: Record<string, DeviceRuntime>; busy: string[]; lastResult: ResultGroup | null;
  activeCue: string; scenario: string; automaticSource: string; activity: Activity[];
  screen: {locked: boolean; asleep: boolean; showSplash: boolean; activity: number};
  firmwareScenario: string; firmware: FirmwareState; virtual: {present: string[]; meta: Record<string, VirtualMetadata>};
}
export interface PreviewState { profile: PreviewProfile; runtime: PreviewRuntime }
export type Surface = 'web' | 'simulator';
export interface PreviewAdapter {
  capture(): PreviewState;
  receive(type: 'profile' | 'runtime', value: unknown, source: Surface): void;
  storage(value: unknown): void;
  disconnected?(): void;
}
export interface Snapshot {
  saved: Config; draft: Config; network: Network; networkDraft: Network; candidate: Network | null;
  runtime: Record<string, DeviceRuntime>; lastResult: ResultGroup | null; previewDraft: boolean;
  scenario: string; automaticSource: string; virtual: { present: string[]; meta: Record<string, VirtualMetadata> };
  busy: string[]; firmware: FirmwareState; activity: Activity[];
  admin: { configured: boolean; initialCode: boolean; authorized: boolean; busy: boolean; cooldown: boolean };
  session: { boot: { active: boolean; completed: number; status: string; leaving: boolean; error: string }; confirmationPending: boolean; locked: boolean; asleep: boolean; showSplash: boolean; passcodeConfigured: boolean; verifying: boolean; cooldown: boolean };
}
export interface WorkspaceAdapter {
  status(): { hostname: string; ip: string; showAddress: boolean; revision: number; dirty: boolean; boot: boolean; saving: boolean; external: boolean };
  route(id: string): void;
}
