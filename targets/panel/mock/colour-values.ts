/** RGB bases and the normalized dimmer are independent. W/X never follow RGB level. */
export type ColourResolution = '8Bit' | '16Bit';
export const colourMaximum = (resolution?: ColourResolution) => resolution === '16Bit' ? 65535 : 255;
export function validColourPrecision(resolution: unknown, level: unknown): boolean {
  return resolution === undefined && level === undefined || (resolution === '8Bit' || resolution === '16Bit') &&
    typeof level === 'number' && Number.isInteger(level) && level >= 0 && level <= 65535;
}
export function dimmedChannels(values: readonly number[], level = 65535): number[] {
  return values.map((value, channel) => channel < 3 ? Math.round(value * level / 65535) : value);
}
export function colourHsv(values: readonly number[], maximum: number) {
  const [r,g,b]=values.map(value=>value/maximum), high=Math.max(r,g,b), low=Math.min(r,g,b), delta=high-low;
  const hue=!delta?0:high===r?((g-b)/delta)%6:high===g?(b-r)/delta+2:(r-g)/delta+4;
  return {h:(hue*60+360)%360,s:high?delta/high:0,v:high};
}
export function hsvChannels(h: number,s: number,v: number,maximum: number): number[] {
  h=((h%360)+360)%360;s=Math.max(0,Math.min(1,s));v=Math.max(0,Math.min(1,v));
  const high=v*s,x=high*(1-Math.abs((h/60)%2-1)),low=v-high;
  return (h<60?[high,x,0]:h<120?[x,high,0]:h<180?[0,high,x]:h<240?[0,x,high]:h<300?[x,0,high]:[high,0,x]).map(n=>Math.round((n+low)*maximum));
}
