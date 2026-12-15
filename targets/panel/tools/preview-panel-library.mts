// SPDX-License-Identifier: MIT
// Host-only, read-only review. Profile and OSC are separate stores on the
// panel. Neither a successful projection nor a matching revision is a write.
import {panel, previewGateway, type InventoryEntry, type PortableCue} from '../../../installer/config-transfer.mjs';
import {defaults} from '../mock/model-policy.ts';
import {decodePanelProfile} from '../panel-web/cue-profile.ts';
import {mediaName} from '../panel-web/discovery.ts';
import {decodePanelOsc} from '../panel-web/osc.ts';

type Profile = ReturnType<typeof decodePanelProfile>;
type Cue = Profile['pages'][number]['cues'][number];
type Group = NonNullable<Profile['groups']>[number];
type Destination = {
  unitId:string; profile:unknown; osc:unknown; inventory?:InventoryEntry[];
  // The active schema alone cannot prove rollback compatibility.
  immediateTouchSupported?:boolean;
};

function freshId(prefix:string, used:Set<string>) {
  const bytes = crypto.getRandomValues(new Uint8Array(8));
  const id = prefix+'-'+Array.from(bytes,b=>b.toString(16).padStart(2,'0')).join('');
  if (used.has(id)) throw Error('ID collision. Start a new review.');
  used.add(id);
  return id;
}

function projectCue(source:PortableCue, sourceGroups:Map<string,string[]>, destination:Profile,
                    groups:Group[], used:Set<string>): Cue {
  if (/[^ -~]/.test(source.name)) throw Error('Use a printable ASCII cue name on this panel.');
  const files = new Map<string,string>();
  const first = source.actions[0];
  const loop = 'loop' in first && first.loop;
  for (const step of source.actions) {
    if (step.kind === 'intensity' || step.kind === 'intensity-release')
      throw Error('This panel cannot store an intensity action.');
    if (step.fadeMs) throw Error('This panel cannot store a playback fade.');
    if (step.kind !== first.kind || ('loop' in step && step.loop !== loop))
      throw Error('Group members need the same playback type and repeat setting.');
    const members = 'group' in step ? sourceGroups.get(step.group)! : [step.mac];
    for (const mac of members) {
      if (!destination.controllers.some(c=>c.mac===mac)) throw Error('Save PixLite '+mac+' on the panel first.');
      const file = 'files' in step ? step.files[mac] : '';
      if ('files' in step && (!mediaName(file) || !file.endsWith(step.kind==='scene'?'.scn':'.pl')))
        throw Error('Check the '+step.kind+' file for '+mac+'.');
      files.set(mac,file);
    }
  }
  const mediaType = first.kind === 'scene' || first.kind === 'playlist' ? first.kind : null;
  const kind = first.kind === 'live' || first.kind === 'blank' ? first.kind : 'file';
  const cue:Cue = {id:freshId('cue',used),label:source.name,visible:true,confirmTouch:source.confirmTouch,
    accentMode:'theme',accent:'#F15A2C',icon:mediaType==='playlist'?'list':kind==='blank'?'stop':'play',
    playback:null,groupPlayback:null};
  // Use destination order, never pair media by list position or IP.
  const members = destination.controllers.map(c=>c.mac).filter(mac=>files.has(mac));
  if (members.length===1) {
    const mac = members[0];
    cue.playback = {mac,kind,file:files.get(mac)!,loop,colour:null};
  } else {
    let group = groups.find(g=>g.members.length===members.length && g.members.every(mac=>files.has(mac)));
    if (!group) {
      if (groups.length===8) throw Error('This cue needs another group. The panel limit is eight.');
      let number = 1;
      while (groups.some(g=>g.name==='Imported '+number)) ++number;
      group = {id:freshId('group',used),name:'Imported '+number,members};
      groups.push(group);
    }
    cue.groupPlayback = {group:group.id,kind,mediaType,loop,colour:null,
      files:mediaType ? members.map(mac=>({mac,file:files.get(mac)!})) : null};
  }
  return cue;
}

export function previewPanelLibrary(text:string, destination:Destination) {
  const layout = defaults();
  const current = decodePanelProfile(destination.profile,layout);
  const savedOsc = decodePanelOsc(destination.osc);
  if (current.schemaVersion!==18) throw Error('Read a current Gateway panel profile.');
  if (current.revision!==savedOsc.revision) throw Error('Panel settings changed. Read the profile and OSC again.');
  const {draft,addressIssues} = previewGateway(text,{board:panel,unitId:destination.unitId,
    revision:current.revision,inventory:destination.inventory,inputs:[],inputIds:[]});
  const {settings,warnings,unresolved} = draft;
  const roster = current.controllers.map(({mac,ip,model})=>({mac,ip,name:model}));
  const issues = addressIssues(roster.filter(item=>settings.controllers.some(c=>c.mac===item.mac)));
  if (unresolved.length) issues.push('Review the unresolved trigger assignments.');
  if (!settings.cues.length) issues.push('The file has no cues. Keep the existing panel pages.');
  if (destination.immediateTouchSupported!==true && settings.cues.some(c=>!c.confirmTouch))
    issues.push('Verify that both firmware slots support immediate taps before replacing cues.');
  const sourceGroups = new Map(settings.groups.map(g=>[g.id,g.members]));
  const groups = structuredClone(current.groups ?? []);
  // Old OSC bindings can outlive a deleted cue. Do not silently reactivate one.
  const used = new Set([...savedOsc.cues,...current.pages.flatMap(p=>p.cues.map(c=>c.id)),...groups.map(g=>g.id)]);
  const projected = new Map<string,Cue>();
  for (const source of settings.cues) {
    try {
      projected.set(source.id,projectCue(source,sourceGroups,current,groups,used));
    } catch (error) {
      if (!(error instanceof Error)) throw error;
      issues.push(source.name+' · '+error.message);
    }
  }
  // panel_osc_save rebuilds all numbers from page order. Never close a gap
  // or give a previously unmapped cue a new network trigger.
  const bindings = settings.osc?.mappings.slice().sort((a,b)=>a.number-b.number);
  if (bindings && (bindings.length!==settings.cues.length ||
      bindings.some((b,i)=>b.number!==i+1) || new Set(bindings.map(b=>b.cueId)).size!==bindings.length))
    issues.push('Panel OSC needs one number per cue, starting at 1 without gaps.');
  const order = bindings?.map(b=>b.cueId) ?? settings.cues.map(c=>c.id);
  if (order.some((id,i)=>id!==settings.cues[i]?.id)) warnings.push('Pages follow the imported OSC numbers.');
  if (savedOsc.port && !settings.osc) warnings.push('This replacement would turn off the panel OSC input.');
  warnings.push('This review replaces all cue pages. Check the home page and touch behaviour.');
  const review = {unitId:destination.unitId,revision:current.revision,warnings,issues,unresolved};
  if (issues.length) return {...review,replacement:null};
  const cues = order.map(id=>projected.get(id)!);
  const pages:Profile['pages'] = [];
  for (let i=0;i<cues.length;i+=6)
    pages.push({id:'page-'+(pages.length+1),name:'Page '+(pages.length+1),cues:cues.slice(i,i+6)});
  const profile = decodePanelProfile({...current,groups,pages,homePage:0},layout);
  const osc = decodePanelOsc({oscVersion:1,revision:current.revision,
    port:settings.osc?.port ?? 0,sender:settings.osc?.sender ?? '',cues:settings.osc?cues.map(c=>c.id):[]});
  return {...review,replacement:{profile,osc}};
}
