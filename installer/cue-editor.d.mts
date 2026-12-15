type OptionRenderer = (value: string, label: string, selected: string) => string
export function cueSelect(field: string, label: string, options: string): string
type CueTarget = {mac:string,ip:string,name?:string,model?:string}
export function cueTargetLabel(controller:CueTarget): string
export function cueTargetOptions(controllers: CueTarget[], selected:string, option:OptionRenderer, missing?:string): string
export function cueFileName(name:string): string
export function cueActionSelect(prefix: string, kind: string, option: OptionRenderer, labels: [string,string,string,string,string?,string?]): string
export function cueRepeatSelect(prefix: string, loop: boolean, option: OptionRenderer, labels: [string,string,string]): string
export function cueMediaOptions(files: string[], selected: string, option: OptionRenderer, placeholder: string,
  savedLabel: (file: string) => string, label: (file: string) => string): string

export function cueMediaMatch(file:string, files?:readonly string[]): ''|'unavailable'|'missing'|'duplicate'

export type CueCopyAction = {
  kind:'live'|'blank'|'file'|'intensity', file?:string, loop?:boolean, fadeMs?:number,
  intensity?:{kind:'set',percent:number,fadeMs?:number}|{kind:'release'}
}
export function cueCopySettings(source:CueCopyAction, destination:CueCopyAction,
  selected:{playback:boolean,intensity:boolean,fades:boolean}, files?:readonly string[]):
  {action:CueCopyAction,skipped:''|'unavailable'|'missing'|'duplicate'|'empty'}
