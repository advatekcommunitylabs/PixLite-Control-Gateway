// Each test run generates its own throwaway signing key.
import {createHash,generateKeyPairSync,sign,constants} from 'node:crypto';
import {crc32} from 'node:zlib';
import {board,sector} from '../docs-site/usb/install.ts';

const keys = generateKeyPairSync('rsa',{modulusLength:3072});
const publicKey = keys.publicKey.export({format:'jwk'});
export function signedFixture(release: number) {
  const bytes = Buffer.alloc(2*sector,0xff);
  bytes[0] = 0xe9;
  bytes.writeUInt16LE(9,12);
  bytes.writeUInt32LE(0xabcd5432,32);
  bytes.write(board.padEnd(24,'\0'),288);
  bytes.writeUInt32LE(release,312);
  bytes[316] = 2;
  bytes[319] = 2;
  const signature = bytes.subarray(sector);
  signature[0] = 0xe7;
  signature[1] = 2;
  createHash('sha256').update(bytes.subarray(0,sector)).digest().copy(signature,4);
  Buffer.from(publicKey.n!,'base64url').reverse().copy(signature,36);
  signature.fill(0,420,424);
  Buffer.from(publicKey.e!,'base64url').reverse().copy(signature,420);
  sign('sha256',bytes.subarray(0,sector),{key:keys.privateKey,padding:constants.RSA_PKCS1_PSS_PADDING,saltLength:32})
    .reverse().copy(signature,812);
  signature.writeUInt32LE(crc32(signature.subarray(0,1196)),1196);
  signature.fill(0,1200,1216);
  return bytes;
}
