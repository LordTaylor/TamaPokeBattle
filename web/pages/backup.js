// Full save backup over Web Serial. No page elements here, so Node can test it with a fake port.
// The board answers with lines starting with "BK "; everything else on the wire is a game log.

const CHUNK = 1024;
const TRIES = 4;
const pause = ms => new Promise(done => setTimeout(done, ms));

export class BackupError extends Error {
  constructor(code, detail = '') {
    super(detail ? `${code}: ${detail}` : code);
    this.code = code;
    this.detail = detail;
  }
}

const TABLE = Uint32Array.from({ length: 256 }, (_, n) => {
  for (let i = 0; i < 8; i++) n = n & 1 ? 0xEDB88320 ^ (n >>> 1) : n >>> 1;
  return n >>> 0;
});
export function crc32(bytes) {
  let crc = 0xFFFFFFFF;
  for (const b of bytes) crc = TABLE[(crc ^ b) & 255] ^ (crc >>> 8);
  return (crc ^ 0xFFFFFFFF) >>> 0;
}
// The file ends with its own CRC, and including it would give the same number for every valid file
export const fileId = bytes => crc32(bytes.subarray(0, -4));
const hex = n => n.toString(16).padStart(8, '0');
const toBase64 = bytes => btoa(String.fromCharCode(...bytes));
const fromBase64 = text => Uint8Array.from(atob(text), c => c.charCodeAt(0));
export const fields = line => Object.fromEntries(line.split(' ').filter(p => p.includes('=')).map(p => p.split(/=(.*)/s)));

// What is inside a backup file, read without the board. null = not a TamaPoke backup.
export function describe(bytes) {
  const magic = String.fromCharCode(...bytes.slice(0, 4));
  if (magic === 'TBK1') return { kind: 'old' };
  if (magic !== 'TBK5' || bytes.length < 56) return null;
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
  const text = (at, n) => new TextDecoder('latin1').decode(bytes.slice(at, at + n)).split('\0')[0];
  if (view.getUint32(8, true) !== bytes.length ||
      view.getUint32(bytes.length - 4, true) !== crc32(bytes.subarray(0, bytes.length - 4))) return { kind: 'damaged' };
  const info = {
    kind: 'full', created: view.getUint32(16, true), firmware: text(20, 24), species: view.getInt16(44, true),
    team: bytes[46], box: view.getUint16(48, true), damagedTeam: bytes[50], nick: '', hasBox: false,
  };
  let at = view.getUint16(12, true);
  for (let i = 0; i < bytes[47] && at + 12 <= bytes.length; i++) {
    const id = view.getUint16(at, true), end = at + 12 + view.getUint32(at + 4, true);
    if (id === 3) info.hasBox = true;
    for (let k = at + 12; id === 1 && k < end;) {
      const name = text(k + 1, bytes[k]), size = view.getUint16(k + 2 + bytes[k], true), data = k + 4 + bytes[k];
      if (name === 'nick') info.nick = text(data, size);
      k = data + size;
    }
    at = end;
  }
  return info;
}

export class Board {
  // reopen: returns the port again after the board restarts (it disconnects from USB for a moment)
  constructor(port, { reopen = async () => port, timeout = 4000, settle = 2000 } = {}) {
    Object.assign(this, { port, reopen, timeout, settle, lines: [], waiting: null, partial: '' });
    this.nonce = Math.floor(Math.random() * 1e6);
  }

  async open() {
    await this.port.open({ baudRate: 115200, bufferSize: 16384 });
    this.mine = true;
    this.lines = [];
    this.partial = '';
    this.lost = false;
    this.stream = this.port.readable;
    this.reader = this.stream.getReader();
    this.writer = this.port.writable.getWriter();
    this.pump = this.listen();
  }

  async listen() {
    const decoder = new TextDecoder('latin1');
    try {
      for (;;) {
        let piece;
        try {
          piece = await this.reader.read();
        } catch (error) {
          // a framing or buffer error only costs some bytes: the port gives a new stream and lost pieces are asked for again
          if (error?.name === 'NetworkError' || !this.port.readable || this.port.readable === this.stream) break;
          this.reader.releaseLock();
          this.stream = this.port.readable;
          this.reader = this.stream.getReader();
          this.partial = '';
          continue;
        }
        const { value, done } = piece;
        if (done) break;
        const parts = (this.partial + decoder.decode(value)).split('\n');
        this.partial = parts.pop();
        this.lines.push(...parts.map(p => p.trim()));
        this.waiting?.();
      }
    } catch { /* cable pulled out: reported by the waiting command */ }
    this.lost = true;
    this.waiting?.();
  }

  // Always releases the port, also after an error, so the installer can use it next.
  async close() {
    if (!this.mine) return;  // opened by someone else, for example the installer
    this.mine = false;
    try { await this.reader?.cancel(); } catch {}
    try { await this.pump; } catch {}
    try { this.reader?.releaseLock(); } catch {}
    try { this.writer?.releaseLock(); } catch {}
    try { await this.port.close(); } catch {}
    this.reader = this.writer = null;
  }

  async write(data) {
    try {
      await this.writer.write(typeof data === 'string' ? new TextEncoder().encode(data) : data);
    } catch {
      throw new BackupError('disconnected');
    }
  }

  async line(match, timeout = this.timeout) {
    const end = Date.now() + timeout;
    for (;;) {
      while (this.lines.length) {
        const line = this.lines.shift();
        if (match(line)) return line;
      }
      if (this.lost) throw new BackupError('disconnected');
      const left = end - Date.now();
      if (left <= 0) throw new BackupError('silent');
      await new Promise(done => {
        const timer = setTimeout(done, left);
        this.waiting = () => { clearTimeout(timer); done(); };
      });
      this.waiting = null;
    }
  }

  // Only the answer to this very command counts: a late one to an earlier command is skipped
  async ask(command, expected, timeout) {
    this.lines = [];
    await this.write(command + '\n');
    return (await this.line(l => l.startsWith(`BK ${expected}`) || l.startsWith('BK ERR '), timeout)).slice(3);
  }

  async command(command, expected, timeout) {
    const answer = await this.ask(command, expected, timeout);
    if (!answer.startsWith('ERR ')) return answer;
    const [, code, ...detail] = answer.split(' ');
    throw new BackupError(code, detail.join(' '));
  }

  // A lost or damaged piece is asked for again
  async retried(command, expected, check) {
    let problem;
    for (let i = 0; i < TRIES; i++) {
      try {
        const result = check(await this.ask(command, expected));
        if (result) return result;
        problem = new BackupError('transfer');
      } catch (error) {
        if (error.code === 'disconnected') throw error;
        problem = error;
      }
    }
    throw problem.code === 'silent' ? problem : new BackupError('transfer');
  }

  // Full backup or the old short one? A quiet 1.38+ game must never be taken for an old one,
  // so "old" needs a valid SAVEGET answer and one more unanswered BKINFO.
  async identify() {
    let info = await this.info();
    if (info) return { info };
    let old;
    try {
      old = await this.downloadOld();
    } catch (error) {
      throw error.code === 'disconnected' ? error : new BackupError('silent');
    }
    info = await this.info();
    return info ? { info } : { old };
  }

  // null = no answer
  async info(tries = 3) {
    for (let i = 0; i < tries; i++) {
      const tag = `INFO n=${++this.nonce} `;
      this.lines = [];
      await this.write(`BKINFO ${this.nonce}\n`);
      try {
        return fields(await this.line(l => l.startsWith('BK ' + tag), 1200));
      } catch (error) {
        if (error.code !== 'silent') throw error;
      }
    }
    return null;
  }

  // which: '' = the game now, 'PREV' = before the last restore, 'NEXT' = the backup being restored
  async download(progress = () => {}, which = '') {
    const head = fields(await this.command(`BKGET ${which}`.trim(), 'GET ', 10000));
    const size = Number(head.bytes), data = new Uint8Array(size);
    for (let at = 0; at < size; at += CHUNK) {
      const count = Math.min(CHUNK, size - at), prefix = `DATA ${at} ${count} `;
      const piece = await this.retried(`BKREAD ${at} ${count}`, prefix, answer => {
        if (!answer.startsWith(prefix)) return null;
        const [crc, text] = answer.slice(prefix.length).split(' ');
        try {
          const bytes = fromBase64(text);
          return bytes.length === count && crc32(bytes) === parseInt(crc, 16) ? bytes : null;
        } catch { return null; }
      });
      data.set(piece, at);
      progress((at + count) / size);
    }
    if (fileId(data) !== parseInt(head.crc, 16) || (!which && describe(data)?.kind !== 'full')) throw new BackupError('transfer');
    return data;
  }

  async upload(data, progress = () => {}) {
    await this.command(`BKPUT ${data.length} ${hex(fileId(data))}`, 'PUT ');
    for (let at = 0; at < data.length; at += CHUNK) {
      const piece = data.subarray(at, at + CHUNK);
      await this.retried(`BKWRITE ${at} ${hex(crc32(piece))} ${toBase64(piece)}`, `WRITE ${at + piece.length}`, answer => !answer.startsWith('ERR '));
      progress((at + piece.length) / data.length);
    }
    return fields(await this.command('BKCHECK', 'CHECK ', 10000));
  }

  async commit(command) {
    const before = (await this.info())?.last;
    if (!before) throw new BackupError('silent');  // without it a lost answer could not be judged
    let answered = true;
    try {
      await this.command(command, 'COMMIT ', 20000);
    } catch (error) {
      if (!['silent', 'disconnected'].includes(error.code)) throw error;
      answered = false;  // the answer got lost, but the board may have decided already
    }
    let info;
    try {
      info = await this.afterRestart();
    } catch (error) {
      if (!answered && error.code === 'no-return') throw new BackupError('unsure');  // maybe it never restarted
      throw error;
    }
    if (!answered && before === 'applied') throw new BackupError('unsure');
    return info;
  }
  restore(data) { return this.commit(`BKCOMMIT ${hex(fileId(data))}`); }
  async undoSummary() { return fields(await this.command('BKUNDO', 'UNDO ', 10000)); }
  undo(summary) { return this.commit(`BKUNDO ${summary.crc}`); }

  async retry() {
    try {
      await this.command('BKRETRY', 'RETRY ');
    } catch (error) {
      if (!['silent', 'disconnected'].includes(error.code)) throw error;  // a lost answer: the board may be restoring already
    }
    return this.afterRestart();
  }

  // The board restarts twice. Success is what it says afterwards, not that the command was accepted.
  async afterRestart() {
    await this.close();
    await pause(this.settle);
    const end = Date.now() + 45000;
    while (Date.now() < end) {
      try {
        this.port = (await this.reopen(this.port)) ?? this.port;
        await this.open();
        const info = await this.info(2);
        if (info?.state === 'restore-failed') throw new BackupError('restore-failed');
        if (info && info.state !== 'pending') {
          if (info.last !== 'applied') throw new BackupError('rolled-back');
          return info;
        }
      } catch (error) {
        if (['restore-failed', 'rolled-back'].includes(error.code)) throw error;
      }
      await this.close();
      await pause(this.settle / 4);
    }
    throw new BackupError('no-return');
  }

  // After an update: the game's first answer, or null when it stays quiet
  async greet(wait = 30000) {
    const end = Date.now() + wait;
    do {
      await pause(this.settle);
      try {
        this.port = (await this.reopen(this.port)) ?? this.port;
        await this.open();
        const info = await this.info(2);
        if (info && info.state !== 'pending') return info;
      } catch { /* still starting */ } finally {
        await this.close();
      }
    } while (Date.now() < end);
    return null;
  }

  // Games up to 1.37.2: the active creature and progress only
  async downloadOld() {
    this.lines = [];
    await this.write('SAVEGET\n');
    const line = await this.line(l => /^SAVEHEX [0-9A-F]+$/.test(l) || l === 'ERR', 6000);
    const text = line.slice(8);
    const data = Uint8Array.from(text.match(/../g) ?? [], b => parseInt(b, 16));
    if (describe(data)?.kind !== 'old') throw new BackupError('transfer');
    return data;
  }

  async restoreOld(data) {
    this.lines = [];
    await this.write(`SAVEPUT ${data.length}\n`);
    if (await this.line(l => l === 'OK' || l === 'ERR') === 'ERR') throw new BackupError('refused');
    await this.write(data);
    let answer;
    try {
      answer = await this.line(l => l === 'DONE' || l === 'ERR', 10000);
    } catch {
      throw new BackupError('unsure-old');  // the creature may be replaced already
    }
    if (answer === 'ERR') throw new BackupError('refused');
  }
}
