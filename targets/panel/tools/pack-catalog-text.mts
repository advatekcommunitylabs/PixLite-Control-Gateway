// Lossless, build-local word substitution. Only generated translation strings
// are packed, never API payloads, filenames or saved configuration.
// A 72-entry dictionary is smaller after gzip for the installed catalogs.
const alphabet='0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ!#$%&()*+,';
export function packCatalogText(text: string): {text:string;words:string} {
  const counts=new Map<string,number>();
  for(const match of text.matchAll(/\p{L}{3,}/gu))counts.set(match[0],(counts.get(match[0])??0)+1);
  const words=[...counts].map(([word,count])=>({word,gain:(Buffer.byteLength(word)-2)*count-Buffer.byteLength(word)-1}))
    .filter(item=>item.gain>0).sort((a,b)=>b.gain-a.gain||(a.word<b.word?-1:a.word>b.word?1:0)).slice(0,alphabet.length).map(item=>item.word);
  const tokens=new Map(words.map((word,index)=>[word,alphabet[index]]));
  return {words:words.join('\n'),text:text.replaceAll('~','~~').replace(/\p{L}{3,}/gu,word=>tokens.has(word)?'~'+tokens.get(word):word)};
}
export function catalogDecoder(): string {
  return `export function unpack(text,words){const dictionary=words.split("\\n");return text.replace(/~(.)/g,(_,key)=>key==='~'?'~':dictionary[${JSON.stringify(alphabet)}.indexOf(key)]);}`;
}
