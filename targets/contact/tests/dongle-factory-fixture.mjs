import {createHash} from 'node:crypto';

// Synthetic header stubs only, with the exact five partition records and
// normal boot selector required by tools/package_sonoff_installer.py.
export function dongleFactoryFixture(){
 const bytes=Buffer.alloc(0xe0000+128,0xff);
 for(const offset of [0x1000,0x10000,0xe0000]){
  bytes[offset]=0xe9;
  bytes[offset+12]=bytes[offset+13]=0;
 }
 const table=bytes.subarray(0x8000,0x9000);
 const rows=[
  [1,2,0x9000,0x5000,'nvs'],
  [1,0,0xe000,0x2000,'otadata'],
  [0,0,0x10000,0xd0000,'safeboot'],
  [0,16,0xe0000,0x2d0000,'app0'],
  [1,130,0x3b0000,0x50000,'spiffs'],
 ];
 rows.forEach(([type,subtype,address,size,label],i)=>{
  const row=table.subarray(i*32,(i+1)*32);
  row.fill(0);
  row.set([0xaa,0x50,type,subtype]);
  row.writeUInt32LE(address,4);
  row.writeUInt32LE(size,8);
  row.write(label,12);
 });
 const end=rows.length*32;
 table.set([0xeb,0xeb],end);
 createHash('md5').update(table.subarray(0,end)).digest().copy(table,end+16);
 bytes.writeUInt32LE(1,0xe000);
 bytes.writeUInt32LE(0x4743989a,0xe000+28);
 bytes.writeUInt32LE(0,0xf000);
 bytes.write('PixLite Gateway USB recovery\r\n\0',0x11000);
 bytes[0xe0000+23]=1;
 createHash('sha256').update(bytes.subarray(0xe0000,-32)).digest().copy(bytes,bytes.length-32);
 return bytes;
}
