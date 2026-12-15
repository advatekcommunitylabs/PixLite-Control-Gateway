// Synthetic loopback TLS policy fixtures. This does not execute ESP-TLS or contact hardware.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { X509Certificate } from 'node:crypto';
import { mkdtempSync, readFileSync, realpathSync, rmSync, rmdirSync, writeFileSync } from 'node:fs';
import type { Socket } from 'node:net';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { connect, createServer } from 'node:tls';

const executable = process.argv[2];
if (!executable) throw Error('Pass the absolute path to an existing OpenSSL 3.5 or newer 3.x executable.');
const openssl = realpathSync(executable);
const temporary = realpathSync(mkdtempSync(join(tmpdir(), 'advatek-controller-tls-')));
const owned = new Set<string>();
function file(name: string) {
  const path = resolve(temporary, name);
  assert.equal(dirname(path), temporary);
  owned.add(path);
  return path;
}
const configuration = file('openssl.cnf');
writeFileSync(configuration, '[req]\nprompt=no\ndistinguished_name=dn\n[dn]\nCN=Synthetic controller TLS fixture\n');
function command(args: string[]) {
  return execFileSync(openssl, args, {encoding: 'utf8', timeout: 5000, windowsHide: true,
    env: {...process.env, OPENSSL_CONF: configuration, OPENSSL_ENGINES: '', OPENSSL_MODULES: ''},
    stdio: ['ignore', 'pipe', 'pipe']});
}
function root(name: string) {
  const key = file(name + '.key'), certificate = file(name + '.pem');
  command(['req', '-x509', '-newkey', 'rsa:2048', '-sha256', '-noenc', '-keyout', key, '-out', certificate,
    '-days', '2', '-subj', '/CN=' + name, '-addext', 'basicConstraints=critical,CA:TRUE,pathlen:1',
    '-addext', 'keyUsage=critical,keyCertSign,cRLSign']);
  return {key, certificate};
}
type Peer = {certificate: string; key: string};
type Case = {name: string; peer: Peer; chain: string; ca: string; hostname?: string; errors: string[]};

async function handshake(test: Case) {
  const sockets = new Set<Socket>(), serverErrors: Error[] = [];
  const server = createServer({key: readFileSync(test.peer.key), cert: test.chain,
    minVersion: 'TLSv1.2', maxVersion: 'TLSv1.2'});
  server.on('connection', socket => {sockets.add(socket); socket.once('close', () => sockets.delete(socket));});
  server.on('error', error => serverErrors.push(error));
  server.on('tlsClientError', () => { /* Expected for refused fixture handshakes. */ });
  try {
    await new Promise<void>((resolve, reject) => {
      server.once('error', reject);
      server.listen(0, '127.0.0.1', () => {server.off('error', reject); resolve();});
    });
    const address = server.address(); assert(address && typeof address !== 'string');
    const result = await new Promise<string | null>((resolve, reject) => {
      let settled = false;
      const client = connect({host: '127.0.0.1', port: address.port, servername: test.hostname,
        ca: test.ca, rejectUnauthorized: true, minVersion: 'TLSv1.2', maxVersion: 'TLSv1.2'});
      const finish = (code: string | null) => {if (!settled) {settled = true; client.destroy(); resolve(code);}};
      client.setTimeout(2000, () => {if (!settled) {settled = true; client.destroy(); reject(Error('TLS fixture timed out'));}});
      client.once('error', error => finish((error as NodeJS.ErrnoException).code ?? error.message));
      client.once('secureConnect', () => {
        if (!client.authorized) {client.destroy(); reject(Error('Accepted an unauthorized fixture connection')); return;}
        finish(null);
      });
    });
    if (!test.errors.length) assert.equal(result, null, test.name);
    else assert(result && test.errors.includes(result), `${test.name}: unexpected result ${result}`);
    assert.deepEqual(serverErrors, []);
    console.log(test.name + ': ' + (result ?? 'verified'));
  } finally {
    const closedSockets = [...sockets].map(socket => new Promise<void>((resolve, reject) => {
      const timer = setTimeout(() => reject(Error('Fixture socket did not close')), 2000);
      socket.once('close', () => {clearTimeout(timer); resolve();});
      socket.destroy();
    }));
    if (server.listening) await new Promise<void>((resolve, reject) => {
      const timer = setTimeout(() => reject(Error('Fixture server did not close')), 2000);
      server.close(error => {clearTimeout(timer); error ? reject(error) : resolve();});
    });
    await Promise.all(closedSockets);
    assert.equal(server.listening, false);
    assert.equal(sockets.size, 0);
  }
}

try {
  const version = command(['version']).trim(), supported = /^OpenSSL 3\.(\d+)\./.exec(version);
  assert(supported && Number(supported[1]) >= 5, 'Fixture certificate dates require OpenSSL 3.5 or newer 3.x.');
  console.log(version);
  const trusted = root('synthetic-controller-root'), foreign = root('unrelated-fixture-root');
  const intermediate: Peer = {key: file('intermediate.key'), certificate: file('intermediate.pem')};
  const request = file('intermediate.csr'), extensions = file('intermediate.cnf');
  command(['genpkey', '-algorithm', 'RSA', '-pkeyopt', 'rsa_keygen_bits:2048', '-out', intermediate.key]);
  command(['req', '-new', '-key', intermediate.key, '-subj', '/CN=Synthetic controller intermediate', '-out', request]);
  writeFileSync(extensions, 'basicConstraints=critical,CA:TRUE,pathlen:0\nkeyUsage=critical,keyCertSign,cRLSign\nsubjectKeyIdentifier=hash\nauthorityKeyIdentifier=keyid:always,issuer\n');
  command(['x509', '-req', '-in', request, '-CA', trusted.certificate, '-CAkey', trusted.key, '-set_serial', '2',
    '-days', '2', '-sha256', '-extfile', extensions, '-out', intermediate.certificate]);
  const leafKey = file('leaf.key');
  command(['genpkey', '-algorithm', 'RSA', '-pkeyopt', 'rsa_keygen_bits:2048', '-out', leafKey]);
  let serial = 3;
  function leaf(name: string, cn: string, san: string | null, days = 2, purpose = 'serverAuth'): Peer {
    const csr = file(name + '.csr'), ext = file(name + '.cnf'), certificate = file(name + '.pem');
    command(['req', '-new', '-key', leafKey, '-subj', '/CN=' + cn, '-out', csr]);
    writeFileSync(ext, 'basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature,keyEncipherment\n' +
      `extendedKeyUsage=${purpose}\nsubjectKeyIdentifier=hash\nauthorityKeyIdentifier=keyid:always,issuer\n` +
      (san ? `subjectAltName=DNS:${san}\n` : ''));
    const validity = days < 0
      ? ['-not_before', '20200101000000Z', '-not_after', '20200102000000Z']
      : ['-days', String(days)];
    command(['x509', '-req', '-in', csr, '-CA', intermediate.certificate, '-CAkey', intermediate.key,
      '-set_serial', String(serial++), ...validity, '-sha256', '-extfile', ext, '-out', certificate]);
    return {key: leafKey, certificate};
  }
  const mac = '02ABCDEF0001';
  const valid = leaf('valid-san', mac, mac), legacy = leaf('valid-cn', mac, null);
  const other = leaf('other-mac', '02ABCDEF0002', '02ABCDEF0002');
  const conflict = leaf('san-conflict', mac, '02ABCDEF0002'), expired = leaf('expired', mac, mac, -1);
  const wrongPurpose = leaf('client-auth', mac, mac, 2, 'clientAuth');
  const corruptPath = file('corrupt-signature.pem'), corruptDer = Buffer.from(new X509Certificate(readFileSync(valid.certificate)).raw);
  corruptDer[corruptDer.length - 1] ^= 1;
  writeFileSync(corruptPath, '-----BEGIN CERTIFICATE-----\n' + corruptDer.toString('base64').match(/.{1,64}/g)!.join('\n') + '\n-----END CERTIFICATE-----\n');
  const corrupt = {key: leafKey, certificate: corruptPath};
  const ca = readFileSync(trusted.certificate, 'utf8'), issuer = readFileSync(intermediate.certificate, 'utf8');
  const chain = (peer: Peer) => readFileSync(peer.certificate, 'utf8') + issuer;
  const badChain = ['UNABLE_TO_GET_ISSUER_CERT_LOCALLY', 'UNABLE_TO_VERIFY_LEAF_SIGNATURE', 'SELF_SIGNED_CERT_IN_CHAIN'];
  const cases: Case[] = [
    {name: 'MAC SAN and trusted chain', peer: valid, chain: chain(valid), ca, hostname: mac, errors: []},
    {name: 'Legacy MAC common name', peer: legacy, chain: chain(legacy), ca, hostname: mac, errors: []},
    {name: 'MAC hostname casing', peer: valid, chain: chain(valid), ca, hostname: mac.toLowerCase(), errors: []},
    {name: 'Wrong device MAC', peer: other, chain: chain(other), ca, hostname: mac, errors: ['ERR_TLS_CERT_ALTNAME_INVALID']},
    {name: 'SAN conflict does not fall back to CN', peer: conflict, chain: chain(conflict), ca, hostname: mac, errors: ['ERR_TLS_CERT_ALTNAME_INVALID']},
    {name: 'Numeric routing address is not certificate identity', peer: valid, chain: chain(valid), ca, errors: ['ERR_TLS_CERT_ALTNAME_INVALID']},
    {name: 'Untrusted root', peer: valid, chain: chain(valid), ca: readFileSync(foreign.certificate, 'utf8'), hostname: mac, errors: badChain},
    {name: 'Missing intermediate', peer: valid, chain: readFileSync(valid.certificate, 'utf8'), ca, hostname: mac, errors: badChain},
    {name: 'Expired leaf', peer: expired, chain: chain(expired), ca, hostname: mac, errors: ['CERT_HAS_EXPIRED']},
    {name: 'Wrong certificate purpose', peer: wrongPurpose, chain: chain(wrongPurpose), ca, hostname: mac, errors: ['INVALID_PURPOSE']},
    {name: 'Modified certificate signature', peer: corrupt, chain: chain(corrupt), ca, hostname: mac, errors: ['CERT_SIGNATURE_FAILURE']},
  ];
  for (const test of cases) await handshake(test);
  console.log(`${cases.length} synthetic loopback TLS policy cases passed. ESP-TLS and live controllers remain unqualified.`);
} finally {
  for (const path of owned) {assert.equal(dirname(path), temporary); rmSync(path, {force: true});}
  rmdirSync(temporary);
}
