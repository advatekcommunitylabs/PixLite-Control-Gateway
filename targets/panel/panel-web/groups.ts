import type {DiscoveredController} from './controllers.ts';

export interface PanelGroup {
  id: string;
  name: string;
  members: string[];
}

export function decodePanelGroups(value: unknown, controllers: DiscoveredController[]): PanelGroup[] {
  if (!Array.isArray(value) || value.length > 8) throw new Error('Use up to eight controller groups.');
  const ids = new Set<string>();
  return value.map((entry: unknown) => {
    if (!entry || typeof entry !== 'object' || Array.isArray(entry)) throw new Error('Invalid controller group.');
    const group = entry as Record<string, unknown>;
    if (Object.keys(group).length !== 3 || typeof group.id !== 'string' ||
        group.id.length < 1 || group.id.length > 64 || /[^A-Za-z0-9_-]/.test(group.id) || ids.has(group.id) ||
        typeof group.name !== 'string' || group.name.length < 1 || group.name.length > 24 ||
        /[^ -~]/.test(group.name) || group.name !== group.name.trim() || !Array.isArray(group.members) ||
        group.members.length < 1 || group.members.length > 16 ||
        group.members.some(mac => typeof mac !== 'string' || !controllers.some(controller => controller.mac === mac)) ||
        new Set(group.members).size !== group.members.length) {
      throw new Error('Use a unique group ID, a name of up to 24 characters and saved controllers only.');
    }
    ids.add(group.id);
    const members = new Set(group.members);
    return {id: group.id, name: group.name,
      members: controllers.filter(controller => members.has(controller.mac)).map(controller => controller.mac)};
  });
}

// Resolve against the current roster on both render and change. A stale
// selection must never drop a member or transfer its file to another device.
export function planCueAddition(controllers: Pick<DiscoveredController,'mac'>[], groups: PanelGroup[],
                                current: string[], next: string) {
  if (!current.length || current.includes(next)) return;
  // 'all' cannot be a controller MAC. The whole roster must fit, including
  // the original members. Never shrink a saved group after a stale selection.
  const all = next === 'all';
  const members = controllers.filter(c=>all || current.includes(c.mac) || c.mac===next).map(c=>c.mac);
  const added = members.length-current.length;
  if (members.length>16 || new Set(members).size!==members.length ||
      new Set(current).size!==current.length || current.some(mac=>!members.includes(mac)) ||
      (all ? added<2 : added!==1)) return;
  const match = groups.find(g=>g.members.length===members.length && members.every(mac=>g.members.includes(mac)));
  if (match || groups.length < 8) return {members,match,added};
}
