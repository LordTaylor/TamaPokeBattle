// Updates the game without erasing the board. No page elements here, so Node can test it with a fake loader.
// The installer from esp-web-tools erases the whole flash unless its manifest asks first. This never erases it.
import { BackupError } from './backup.js';

const PARTITIONS = 0x8000;
const SECTOR = 4096;
// [start, end) of what belongs to the player: the save (nvs), then the Pokebox with the backup slots
const SAVED = [[0x9000, 0xE000], [0x610000, 0x710000]];
const pause = ms => new Promise(done => setTimeout(done, ms));

// Is version a newer than b? '1.46.0-east-blue' > '1.45.1-east-blue'
export function newer(a, b) {
  const [x, y] = [a, b].map(v => v.split('-')[0].split('.').map(Number));
  for (let i = 0; i < 3; i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) > (y[i] || 0);
  return false;
}

export function touchesSave(images) {
  return images.some(({ address, data }) => {
    const end = Math.ceil((address + data.length) / SECTOR) * SECTOR;  // flash is erased in whole sectors
    return SAVED.some(([from, to]) => address < to && end > from);
  });
}

// Everything is downloaded and checked before the board is touched
export async function loadImages(url, get = fetch) {
  const read = async (address, how) => {
    let answer;
    try { answer = await get(address); } catch { throw new BackupError('download'); }
    if (!answer.ok) throw new BackupError('download', String(answer.status));
    try { return await answer[how](); } catch { throw new BackupError('download'); }
  };
  const manifest = await read(url, 'json');
  const build = manifest.builds.find(b => b.chipFamily === 'ESP32-S3');
  const images = await Promise.all(build.parts.map(async part => ({
    address: part.offset, data: new Uint8Array(await read(new URL(part.path, url), 'arrayBuffer')),
  })));
  const at = address => images.find(i => i.address === address)?.data;
  if (at(0)?.[0] !== 0xE9 || at(0x10000)?.[0] !== 0xE9 || at(PARTITIONS)?.[0] !== 0xAA || touchesSave(images)) throw new BackupError('bad-image');
  return { version: manifest.version, images };
}

// lib: esptool-js. The port must be closed. 'write' means that the game may be incomplete, the save is not.
export async function flash(port, images, lib, progress = () => {}) {
  const transport = new lib.Transport(port);
  const loader = new lib.ESPLoader({ transport, baudrate: 115200, enableTracing: false });
  const layout = images.find(i => i.address === PARTITIONS).data;
  let connected = false;
  try {
    try {
      await loader.main();
    } catch (error) {
      throw new BackupError('bootloader', error?.message);
    }
    connected = true;
    if (loader.chip.CHIP_NAME !== 'ESP32-S3') throw new BackupError('wrong-chip', loader.chip.CHIP_NAME);
    let present;
    try {
      present = await loader.readFlash(PARTITIONS, layout.length);
    } catch (error) {
      throw new BackupError('bootloader', error?.message);
    }
    await pause(200);  // the checksum that ends a read must arrive before the next command, which clears the input
    // another layout keeps its data elsewhere, so writing could hit it
    if (present.length !== layout.length || !present.every((b, i) => b === layout[i])) throw new BackupError('layout');
    const files = images.filter(i => i.address !== PARTITIONS);  // the same table is there already
    const total = files.reduce((sum, f) => sum + f.data.length, 0);
    try {
      await loader.writeFlash({
        fileArray: files, flashSize: 'keep', flashMode: 'keep', flashFreq: 'keep', eraseAll: false, compress: true,
        reportProgress: (index, written, size) => {
          const before = files.slice(0, index).reduce((sum, f) => sum + f.data.length, 0);
          progress((before + files[index].data.length * written / size) / total);
        },
      });
    } catch (error) {
      throw new BackupError('write', error?.message);
    }
  } finally {
    // also after an error: the board goes back to the game and the port becomes free
    if (connected) {
      try {
        await transport.setRTS(true);
        await pause(100);
        await loader.after();
      } catch {}
    }
    try { await transport.disconnect(); } catch {}
  }
}
