// node --test tests/update_page_test.mjs
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import { test } from 'node:test';
import { Board } from '../web/pages/backup.js';
import { flash, loadImages, newer, touchesSave } from '../web/pages/update.js';

const web = new URL('../web/', import.meta.url);
const get = async url => ({
  ok: fs.existsSync(url), status: 404,
  json: async () => JSON.parse(fs.readFileSync(url)),
  arrayBuffer: async () => Uint8Array.from(fs.readFileSync(url)).buffer,
});
const code = expected => error => { assert.equal(error.code, expected); return true; };
const released = () => loadImages(new URL('manifest-world.json', web), get);

// 16 MB of flash behind the few esptool-js calls that the update uses
function fakeTool({ chip = 'ESP32-S3', table, failWrite = false, noBoot = false } = {}) {
  const memory = new Uint8Array(16 * 1024 * 1024).fill(0x5A), log = [];
  if (table) memory.set(table, 0x8000);
  class Transport {
    async setRTS() {}
    async disconnect() { log.push('closed'); }
  }
  class ESPLoader {
    chip = { CHIP_NAME: chip };
    async main() { if (noBoot) throw new Error('no sync'); }
    async flashMd5sum(at, size) { return createHash('md5').update(memory.subarray(at, at + size)).digest('hex'); }
    async eraseFlash() { log.push('ERASED'); memory.fill(0xFF); }
    async writeFlash(options) {
      if (options.eraseAll) await this.eraseFlash();
      log.push('write');
      options.fileArray.forEach(({ address, data }, i) => {
        if (failWrite && i === 1) throw new Error('lost');
        memory.fill(0xFF, address, Math.ceil((address + data.length) / 4096) * 4096);
        memory.set(data, address);
        options.reportProgress(i, 1, 1);
      });
    }
    async after() { log.push('reset'); }
  }
  return { lib: { Transport, ESPLoader }, memory, log };
}
const untouched = (memory, from, to) => memory.subarray(from, to).every(b => b === 0x5A);

test('compares versions by number', () => {
  assert.equal(newer('1.46.0-east-blue', '1.45.1-east-blue'), true);
  assert.equal(newer('1.9.0', '1.10.0'), false);
  assert.equal(newer('1.45.1-east-blue', '1.45.1-east-blue'), false);
});

test('the released images stay away from the save and the Pokebox', async () => {
  const { images } = await released();
  assert.equal(images.length, 5);
  assert.equal(touchesSave(images), false);
  for (const [address, length] of [[0x8000, 4097], [0x9000, 1], [0xD000, 1], [0x610000, 1], [0x70F000, 1], [0x600000, 0x10001]])
    assert.equal(touchesSave([{ address, data: new Uint8Array(length) }]), true, address.toString(16));
});

test('an update writes the game and keeps the save, the Pokebox and the backup slots', async () => {
  const { images } = await released();
  const { lib, memory, log } = fakeTool({ table: images[1].data });
  const seen = [];
  await flash({}, images, lib, p => seen.push(p));
  assert.deepEqual(log, ['write', 'reset', 'closed']);
  assert.ok(untouched(memory, 0x9000, 0xE000));
  assert.ok(untouched(memory, 0x610000, 0x710000));
  for (const { address, data } of images) assert.deepEqual(memory.slice(address, address + data.length), data);
  assert.equal(seen.at(-1), 1);
});

test('another board or layout is left alone and goes back to its game', async () => {
  const { images } = await released();
  for (const [options, expected] of [[{}, 'layout'], [{ chip: 'ESP32-C3', table: images[1].data }, 'wrong-chip']]) {
    const { lib, memory, log } = fakeTool(options);
    await assert.rejects(flash({}, images, lib), code(expected));
    assert.deepEqual(log, ['reset', 'closed']);
    assert.ok(untouched(memory, 0, 0x8000));
  }
});

test('failures free the port and keep the save', async () => {
  const { images } = await released();
  let { lib, memory, log } = fakeTool({ table: images[1].data, failWrite: true });
  await assert.rejects(flash({}, images, lib), code('write'));
  assert.equal(log.at(-1), 'closed');
  assert.ok(untouched(memory, 0x9000, 0xE000) && untouched(memory, 0x610000, 0x710000));
  ({ lib, log } = fakeTool({ noBoot: true }));
  await assert.rejects(flash({}, images, lib), code('bootloader'));
  assert.deepEqual(log, ['closed']);
});

test('nothing is flashed when a download fails or an image is wrong', async () => {
  const url = new URL('manifest-world.json', web);
  await assert.rejects(loadImages(url, async u => (String(u).includes('graphics') ? { ok: false, status: 404 } : get(u))), code('download'));
  await assert.rejects(loadImages(url, async () => { throw new Error('offline'); }), code('download'));
  await assert.rejects(loadImages(url, async u => (String(u).includes('app.bin') ? { ok: true, arrayBuffer: async () => new TextEncoder().encode('<html>').buffer } : get(u))), code('bad-image'));
});

test('a board that stays quiet after the update is reported, not awaited forever', async () => {
  const board = new Board({ open: async () => { throw new Error('gone'); } }, { settle: 1 });
  assert.equal(await board.greet(20), null);
});
