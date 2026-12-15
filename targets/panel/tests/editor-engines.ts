// Default tests keep all Playwright engines. The optional Windows pass
// requests installed Edge explicitly and must fail if Edge is missing.
import {chromium, firefox, webkit, type BrowserType} from 'playwright';

const requested = process.env.ADVATEK_EDITOR_ENGINE;
if (requested && requested !== 'msedge') throw Error('Unknown editor fixture engine');
const engines:Record<string,BrowserType> = requested ? {msedge:chromium} : {chromium,firefox,webkit};

export const editorEngines = Object.entries(engines).map(([engine,launcher])=>({
  engine,
  async launch() {
    const browser = await launcher.launch(engine === 'msedge' ? {channel:engine} : {});
    console.log(engine, browser.version());
    return browser;
  }
}));
