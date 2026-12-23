// node --test tests/backup_page_test.mjs
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { Board, crc32, describe, fileId } from '../web/pages/backup.js';

const enc = new TextEncoder();
const hex = n => n.toString(16).padStart(8, '0');

function image({ nick = 'VERITY', team = 4, box = 2, withBox = true } = {}) {
  const key = (name, type, data) => [name.length, ...enc.encode(name), type, data.length & 255, data.length >> 8, ...data];
  const section = (id, body) => {
    const h = new DataView(new ArrayBuffer(12));
    h.setUint16(0, id, true); h.setUint16(2, 1, true); h.setUint32(4, body.length, true); h.setUint32(8, crc32(body), true);
    return [...new Uint8Array(h.buffer), ...body];
  };
  const body = [...section(1, [...key('dexn', 4, [133, 1]), ...key('nick', 6, enc.encode(nick))]),
    ...section(2, new Array(200).fill(7)), ...(withBox ? section(3, new Array(box * 40).fill(9)) : [])];
  const out = new Uint8Array(52 + body.length + 4), v = new DataView(out.buffer);
  out.set(enc.encode('TBK5')); v.setUint32(8, out.length, true); v.setUint16(12, 52, true); v.setUint32(16, 1767225600, true);
  out.set(enc.encode('1.38.0-world'), 20); v.setInt16(44, 389, true); out[46] = team; out[47] = withBox ? 3 : 2;
  v.setUint16(48, withBox ? box : 0, true); out.set(body, 52);
  v.setUint32(out.length - 4, crc32(out.subarray(0, -4)), true);
  return out;
}

// A board on the other end of a Web Serial port. Options break one thing at a time.
class FakePort {
  constructor(options = {}) {
    Object.assign(this, { file: image(), old: false, failOnce: new Set(), last: 'none', opened: 0, log: [], commits: 0 }, options);
  }
  async open() {
    if (this.busy) throw new Error('Failed to open serial port');
    assert.ok(!this.isOpen, 'port opened twice');
    this.isOpen = true;
    this.opened++;
    this.readable = new ReadableStream({ start: c => { this.out = c; } });
    let pending = '';
    this.writable = new WritableStream({ write: bytes => {
      if (this.gone) throw new Error('lost');
      if (this.raw) { this.raw = false; this.received = bytes; if (!this.muteDone) this.send('DONE\n'); return; }
      pending += new TextDecoder('latin1').decode(bytes);
      const lines = pending.split('\n');
      pending = lines.pop();
      lines.forEach(l => this.handle(l));
    } });
  }
  async close() {
    assert.ok(!this.readable.locked && !this.writable.locked, 'locks must be released before closing');
    this.isOpen = false;
  }
  send(text) {  // cut into odd pieces, with game logs in between
    const bytes = enc.encode('STEP 12 BKINFO\n' + text);
    for (let at = 0; at < bytes.length; at += 37) this.out.enqueue(bytes.slice(at, at + 37));
  }
  unplug() { this.gone = true; this.out.error(new Error('The device has been lost.')); }
  once(name) { return this.failOnce.delete(name); }
  handle(line) {
    this.log.push(line);
    const [name, a, b, text] = line.split(' ');
    if (this.old) {
      if (name === 'SAVEGET') this.send(`SAVE 6\nSAVEHEX ${Buffer.from('TBK1ab').toString('hex').toUpperCase()}\nDONE\n`);
      if (name === 'SAVEPUT') { this.raw = !this.refuse; this.send(this.refuse ? 'ERR\n' : 'OK\n'); }
      return;
    }
    if (name === 'SAVEGET' && this.quietInfo) { this.quietInfo = 0; this.send(`SAVE 6\nSAVEHEX ${Buffer.from('TBK1ab').toString('hex').toUpperCase()}\nDONE\n`); }
    if (name === 'BKINFO' && this.quietInfo > 0) return;
    if (name === 'BKINFO') this.send(`BK INFO n=${a} proto=1 state=${this.state ?? 'ready'} team=4 box=2 last=${this.last}\n`);
    if (name === 'BKRETRY') { this.state = 'ready'; this.last = 'applied'; if (!this.muteRetry) this.send('BK RETRY ok\n'); }
    if (name === 'BKGET' && a && this.lostImages?.includes(a)) return this.send('BK ERR no-image\n');
    if (name === 'BKGET') this.send(this.busyGame ? 'BK ERR busy trade\n' : `BK GET bytes=${this.file.length} crc=${hex(fileId(this.file))} hasbox=1\n`);
    if (name === 'BKREAD') {
      if (this.unplugAt === Number(a)) return this.unplug();
      if (this.once('read-lost')) return;
      const part = this.file.slice(Number(a), Number(a) + Number(b));
      const sum = crc32(part);
      if (this.once('read-damaged')) part[3] ^= 1;
      this.send(`BK DATA ${a} ${b} ${hex(sum)} ${Buffer.from(part).toString('base64')}\n`);
    }
    if (name === 'BKPUT') { this.upload = new Uint8Array(Number(a)); this.got = 0; this.send('BK PUT ok\n'); }
    if (name === 'BKWRITE') {
      if (this.once('write-lost')) return;
      if (this.once('write-damaged') || this.alwaysBad) return this.send('BK ERR chunk\n');
      const part = Buffer.from(text, 'base64');
      assert.equal(hex(crc32(part)), b);
      this.upload.set(part, Number(a));
      this.got = Number(a) + part.length;
      if (this.once('write-late')) return this.late = `BK WRITE ${this.got}\n`;
      this.send((this.late ?? '') + `BK WRITE ${this.got}\n`);
      this.late = null;
    }
    if (name === 'BKCHECK') this.send(this.reject ? `BK ERR ${this.reject}\n` : 'BK CHECK active=389 team=4 box=2 boxkept=0 now_team=1\n');
    if (name === 'BKUNDO' && !a) this.send('BK UNDO crc=0000abcd team=1\n');
    if (name === 'BKCOMMIT' || (name === 'BKUNDO' && a)) { this.commits++; this.last = this.outcome ?? 'applied'; this.state = this.after; if (!this.muteCommit) this.send('BK COMMIT ok\n'); }
  }
}

async function connected(options) {
  const port = new FakePort(options);
  const board = new Board(port, { timeout: 150, settle: 5 });
  await board.open();
  return { port, board };
}
const code = expected => error => { assert.equal(error.code, expected); return true; };

test('describes files without a board', () => {
  const info = describe(image());
  assert.deepEqual([info.kind, info.nick, info.team, info.box, info.hasBox, info.species, info.firmware], ['full', 'VERITY', 4, 2, true, 389, '1.38.0-world']);
  assert.equal(describe(image({ withBox: false })).hasBox, false);
  const broken = image();
  broken[100] ^= 1;
  assert.equal(describe(broken).kind, 'damaged');
  assert.equal(describe(image().slice(0, 200)).kind, 'damaged');
  assert.equal(describe(enc.encode('TBK1....')).kind, 'old');
  assert.equal(describe(enc.encode('hello')), null);
  assert.equal(describe(new Uint8Array()), null);
});

test('saves despite logs, lost and damaged pieces', async () => {
  const file = image({ box: 60 });
  const { port, board } = await connected({ file, failOnce: new Set(['read-lost', 'read-damaged']) });
  assert.equal((await board.info()).state, 'ready');
  const seen = [];
  assert.deepEqual(await board.download(p => seen.push(p)), file);
  assert.equal(seen.at(-1), 1);
  await board.close();
  assert.equal(port.isOpen, false);
});

test('restores, repeats lost pieces and waits for the restart', async () => {
  const file = image({ box: 60 });
  const { port, board } = await connected({ failOnce: new Set(['write-lost', 'write-damaged']) });
  assert.equal((await board.upload(file)).team, '4');
  assert.deepEqual(port.upload, file);
  assert.equal((await board.restore(file)).last, 'applied');
  assert.equal(port.log.find(l => l.startsWith('BKCOMMIT')), `BKCOMMIT ${hex(fileId(file))}`);
  assert.equal(port.opened, 2);
  await board.close();
});

test('a lost final answer is resolved by asking the board after the restart', async () => {
  assert.notEqual(fileId(image()), fileId(image({ nick: 'OTHER' })));
  for (const [last, outcome] of [['none', null], ['applied', 'unsure']]) {
    const { board } = await connected({ muteCommit: true, last });
    board.command = (line, expected, ms) => Board.prototype.command.call(board, line, expected, Math.min(ms ?? 150, 150));
    if (outcome) await assert.rejects(board.restore(image()), code(outcome));
    else assert.equal((await board.restore(image())).last, 'applied');
    await board.close();
  }
});

test('undo confirms the exact image', async () => {
  const { port, board } = await connected();
  const summary = await board.undoSummary();
  await board.undo(summary);
  assert.ok(port.log.includes('BKUNDO 0000abcd'));
  await board.close();
});

test('failures are reported and never reach the decision', async () => {
  for (const [options, expected] of [[{ reject: 'newer' }, 'newer'], [{ reject: 'bad-value nick' }, 'bad-value'], [{ alwaysBad: true }, 'transfer']]) {
    const { port, board } = await connected(options);
    await assert.rejects(board.upload(image()), code(expected));
    assert.equal(port.commits, 0);
    await board.close();
    assert.equal(port.isOpen, false);
  }
  const { board } = await connected({ busyGame: true });
  await assert.rejects(board.download(), code('busy'));
  await board.close();
});

test('a rollback or a stopped board is not a success', async () => {
  let { board } = await connected({ outcome: 'rolled-back' });
  await assert.rejects(board.restore(image()), code('rolled-back'));
  await board.close();
  ({ board } = await connected({ after: 'restore-failed' }));
  await assert.rejects(board.restore(image()), code('restore-failed'));
  await board.close();
});

test('pulling the cable out ends the transfer and frees the port', async () => {
  const { port, board } = await connected({ file: image({ box: 60 }), unplugAt: 1024 });
  await assert.rejects(board.download(), code('disconnected'));
  await board.close();
  assert.equal(port.isOpen, false);
});

test('old firmware: the short backup only', async () => {
  const { port, board } = await connected({ old: true });
  assert.equal(await board.info(1), null);
  const data = await board.downloadOld();
  assert.equal(describe(data).kind, 'old');
  await board.restoreOld(data);
  assert.deepEqual(port.received, data);
  port.refuse = true;
  await assert.rejects(board.restoreOld(data), code('refused'));
  await board.close();
});

test('a quiet new game is not taken for an old one', async () => {
  const fast = board => { const info = board.info.bind(board); board.info = () => info(1); };
  let { board } = await connected({ quietInfo: 1 });
  fast(board);
  assert.equal((await board.identify()).info.state, 'ready');
  await board.close();
  ({ board } = await connected({ old: true }));
  fast(board);
  assert.equal(describe((await board.identify()).old).kind, 'old');
  await board.close();
});

test('no decision without a known state before it', async () => {
  const { port, board } = await connected({ quietInfo: 99 });
  await assert.rejects(board.restore(image()), code('silent'));
  assert.equal(port.commits, 0);
  await board.close();
});

test('a late answer is not taken for the next one', async () => {
  const file = image({ box: 90 });
  const { port, board } = await connected({ failOnce: new Set(['write-late']) });
  await board.upload(file);
  assert.deepEqual(port.upload, file);
  await board.close();
});

test('old format: a lost DONE means the creature may be replaced', async () => {
  const { board } = await connected({ old: true, muteDone: true });
  const line = board.line.bind(board);
  board.line = (match, ms) => line(match, Math.min(ms ?? 150, 150));
  await assert.rejects(board.restoreOld(enc.encode('TBK1ab')), code('unsure-old'));
  await board.close();
});

test('a port opened by someone else stays open', async () => {
  const port = new FakePort();
  await port.open();
  port.busy = true;
  const board = new Board(port);
  await assert.rejects(board.open());
  await board.close();
  assert.equal(port.isOpen, true);
});

test('a stopped board: missing images are named and a retry survives a lost answer', async () => {
  for (const muteRetry of [false, true]) {
    const { board } = await connected({ state: 'restore-failed', lostImages: ['PREV'], muteRetry });
    await assert.rejects(board.download(undefined, 'PREV'), code('no-image'));
    assert.equal(describe(await board.download(undefined, 'NEXT')).kind, 'full');
    assert.equal((await board.retry()).last, 'applied');
    await board.close();
  }
});
