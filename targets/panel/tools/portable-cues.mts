// SPDX-License-Identifier: MIT
// Host-side bridge to the version 2 transfer draft. A local panel backup
// alone cannot populate it: OSC numbers live outside the panel profile.
import {defaults} from '../mock/model-policy.ts';
import {decodePanelProfile} from '../panel-web/cue-profile.ts';
import {decodePanelOsc} from '../panel-web/osc.ts';

type Target = {mac:string} | {group:string};
type Playback = Target & ({kind:'live'|'blank'} |
  {kind:'scene'|'playlist'; files:Record<string,string>; loop:boolean});

export function reviewPanelLibrary(name:string, rawProfile:unknown, rawOsc:unknown) {
  const profile = decodePanelProfile(rawProfile, defaults());
  const osc = decodePanelOsc(rawOsc);
  if (profile.schemaVersion !== 18) throw Error('Read a current Gateway panel profile.');
  if (profile.revision !== osc.revision) throw Error('Panel settings changed. Read the profile and OSC again.');
  const issues:string[] = [], warnings:string[] = [];
  const controllers = profile.controllers.map(({mac,ip,model})=>({mac,ip,name:model}));
  const groups = profile.groups ?? [];
  // Native profile IDs can be longer than the shared IDs. Truncating them
  // could merge unrelated groups, or redirect a saved trigger.
  for (const group of groups) {
    if (group.id.length > 24) issues.push(group.name + ' needs a shorter group ID.');
  }
  const cues:{id:string; name:string; confirmTouch:boolean; actions:Playback[]}[] = [];
  const source = profile.pages.flatMap(page=>page.cues);
  for (const cue of source) {
    const {playback,groupPlayback} = cue;
    const action = playback ?? groupPlayback;
    if (cue.id.length > 24) issues.push(cue.label + ' needs a shorter cue ID.');
    if (!cue.visible) warnings.push(cue.label + ' is hidden on the panel. Check its triggers on the receiving gateway.');
    if (!action) {
      issues.push(cue.label + ' needs an assigned PixLite action.');
      continue;
    }
    const target:Target = 'group' in action ? {group:action.group} : {mac:action.mac};
    let step:Playback;
    if (action.kind === 'blank' || action.kind === 'live') step = {...target,kind:action.kind};
    else if (action.kind === 'file') {
      const items = 'group' in action ? action.files : [action];
      if (!items?.length) throw Error('Read the file assignments again.');
      // An empty member is allowed on the panel and reported as missing
      // at playback. Never shrink that group or use another member's file.
      for (const item of items) {
        if (!item.file) issues.push(cue.label + ' needs a file for ' + item.mac + '.');
      }
      step = {...target,kind:items[0].file.endsWith('.pl') ? 'playlist' : 'scene',
        files:Object.fromEntries(items.map(({mac,file})=>[mac,file])),loop:action.loop};
    } else {
      issues.push(cue.label + ' uses a panel colour layout that cannot be transferred.');
      continue;
    }
    cues.push({id:cue.id,name:cue.label,confirmTouch:cue.confirmTouch === true,actions:[step]});
  }
  // Panel order can change independently of saved OSC slots. Never
  // renumber after a deletion or turn a missing reply into "OSC disabled".
  const mappings = osc.cues.map((cueId,i)=>{
    const number = i+1;
    if (!source.some(cue=>cue.id===cueId)) issues.push('OSC ' + number + ' points to a missing cue.');
    return {number,cueId};
  });
  // This is the entire cue library or nothing. exportGateway performs the
  // common schema checks. No session, local PIN, layout or pairing travels.
  const settings = issues.length ? null : {name,controllers,groups,cues,inputs:[],
    osc:osc.port ? {port:osc.port,sender:osc.sender,mappings} : null};
  return {revision:profile.revision,settings,issues,warnings};
}
