// SPDX-License-Identifier: MIT
// Read-only surface used by the panel host tools. The JSON boundary is
// validated at runtime by previewGateway before these types are exposed.
export const panel: 'portworld-yc-sm43p-395hsd';
export const dongle: 'sonoff-dongle-m-mg24';
export interface InventoryEntry { mac:string; ip:string; files?:string[] }
type Trigger = {number:number;cueId:string} | {id:string;cueId:string};
type Action = ({mac:string}|{group:string}) & (
  {kind:'scene'|'playlist'; files:Record<string,string>; loop:boolean; fadeMs?:number} |
  {kind:'live'|'blank'; fadeMs?:number} |
  {kind:'intensity'; percent:number; fadeMs?:number} |
  {kind:'intensity-release'}
);
export interface PortableCue {id:string; name:string; confirmTouch:boolean; actions:Action[]}
export function previewGateway(text:string, destination:{
  board:typeof panel|typeof dongle; unitId:string; revision:number; inventory?:InventoryEntry[];
  inputs:{id:string;cueId:string}[]; inputIds:string[];
}):{
  draft:{
    warnings:string[]; unresolved:Trigger[];
    settings:{
      controllers:{mac:string;name:string;ip:string}[];
      groups:{id:string;name:string;members:string[]}[];
      cues:PortableCue[];
      osc:null|{sender:string;port:number;mappings:{number:number;cueId:string}[]};
    };
  };
  addressIssues(controllers:{mac:string;name:string;ip:string}[]):string[];
};
