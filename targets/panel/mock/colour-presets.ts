export type ColourPresets = [string, string, string];

export function validColourPresets(value: unknown): value is ColourPresets {
  return Array.isArray(value) && value.length === 3 && [0,1,2].every(index =>
    typeof value[index] === 'string' && value[index].length === 7 && /^#[0-9a-fA-F]{6}$/.test(value[index]));
}

export function colourPresets(value: unknown = ['#FF0000', '#00FF00', '#0000FF']): ColourPresets {
  if (!validColourPresets(value)) throw Error('Use three hex colours.');
  return [value[0].toUpperCase(), value[1].toUpperCase(), value[2].toUpperCase()];
}
