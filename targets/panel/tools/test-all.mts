// Host-only full suite. Uses private disposable loopback previews, never user tabs.
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { preview, type PreviewServer } from 'vite';

const root = fileURLToPath(new URL('../', import.meta.url));
const npmCli = process.env.npm_execpath;
if (!npmCli) throw Error('Run the complete suite with npm run test:all.');

function script(name: string, environment: NodeJS.ProcessEnv = process.env): Promise<void> {
  return new Promise((resolve, reject) => {
    const child = spawn(process.execPath, [npmCli!, 'run', name], {
      cwd: root, env: environment, stdio: 'inherit', windowsHide: true,
    });
    child.once('error', reject);
    child.once('close', code => code === 0 ? resolve() : reject(Error(`${name} exited with code ${code}`)));
  });
}

function origin(server: PreviewServer): string {
  const address = server.httpServer.address();
  if (!address || typeof address === 'string') throw Error('Preview has no loopback TCP port.');
  return `http://127.0.0.1:${address.port}`;
}

const servers: PreviewServer[] = [];
try {
  await script('build:guide');
  await script('test');
  await script('test:usb');
  await script('check:assets');
  await script('check:guide');
  for (const mode of ['production', 'embedded']) {
    servers.push(await preview({
      root, configFile: fileURLToPath(new URL('../vite.config.mts', import.meta.url)), mode,
      preview: { host: '127.0.0.1', port: 0, strictPort: true, open: false },
    }));
  }
  // Focused-run overrides must never turn this command into a partial suite.
  const environment = { ...process.env, MOCK_URL: origin(servers[0]), DEVICE_URL: origin(servers[1]), BROWSERS: 'chromium,firefox,webkit', TEST_FILES: '', RESPONSIVE_INTERACTIONS_ONLY: '0' };
  console.log(`Disposable previews: ${environment.MOCK_URL} and ${environment.DEVICE_URL}`);
  await script('test:browser', environment);
  await script('test:cue-pointer', environment);
  await script('test:responsive', environment);
  await script('test:guide', environment);
  await Promise.all(servers.map(server => server.close()));
  servers.length=0;
  await script('test:installed');
  console.log('Full offline suite passed.');
} finally {
  await Promise.all(servers.map(server => server.close()));
  console.log('Disposable previews closed.');
}
