import * as L from './i18n.ts';

// One ordered registry for navigation, headings and route validation.
export function sections() {
  return {
    overview: ['th-large', L.text('Overview'), L.text('Panel and controller status.')],
    devices: ['server', 'PixLites', L.text('Manage controller names and media. Discover and add controllers.')],
    groups: ['list', L.text('Groups'), L.text('Select controllers to operate together.')],
    pages: ['th-large', L.text('Panel pages'), L.text('Arrange operator controls, then save your draft.')],
    display: ['sliders-h', L.text('Display'), L.text('Set the home page, screen brightness and idle behaviour.')],
    visibility: ['cog', L.text('Visibility'), L.text('Choose which commands, cue buttons and media appear in the operator controls. Hidden items stay saved.')],
    controls: ['sliders-h', L.text('Output controls'), L.text('Playback, colour and intensity for the selected controllers.')],
    protection: ['cog', L.text('Protected actions'), L.text('Choose which commands, scenes and playlists require confirmation.')],
    network: ['arrow-right', L.text('Network'), L.text('Configure Ethernet addressing and administrator access.')],
    backup: ['cog', L.text('Backup'), L.text('Export or restore your panel settings. Credentials are excluded.')],
    firmware: ['server', L.text('Firmware update'), L.text('Install an application image from your computer over Ethernet.')],
    diagnostics: ['list', L.text('Diagnostics'), L.text('Connection details and recent activity.')],
  } as const;
}

export type SectionId = keyof ReturnType<typeof sections>;
export const isSection = (id: string): id is SectionId => Object.hasOwn(sections(), id);
