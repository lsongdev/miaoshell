import test from 'node:test';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { boards, checkDevice, checkImage, checkInstallDevice, checkInstallKit, parseCatalog, sha256 } from '../docs/web/firmware.mjs';

const build = process.env.MIAOSHELL_SITE;
test('the latest release provides a verified app image per board', { skip: !build }, async () => {
  const catalog = parseCatalog(JSON.parse(await readFile(build + '/firmware/index.json')));
  for (const [id, board] of Object.entries(boards)) {
    const asset = catalog.assets[id];
    const bytes = await readFile(build + '/firmware/' + asset.name);
    await checkImage(bytes, board, asset);
    const corrupt = Buffer.from(bytes);
    corrupt[corrupt.length - 1] ^= 1;
    await assert.rejects(checkImage(corrupt, board, asset), /下载校验失败/);
    const other = board.chip === 'ESP32' ? boards.folotoy : boards.xiaomiao;
    await assert.rejects(checkImage(bytes, other, asset), /应用镜像/);
  }
});

test('bad chip is rejected before any read; bad layout before OTA reads', async () => {
  let reads = 0;
  const loader = { chip: { CHIP_NAME: 'ESP32-C3' }, readFlash: async () => { reads++; return new Uint8Array(3072); } };
  await assert.rejects(checkDevice(loader, boards.xiaomiao), /所选型号/);
  assert.equal(reads, 0);
  await assert.rejects(checkDevice(loader, boards.folotoy), /设备分区/);
  assert.equal(reads, 1);
});

test('a malformed catalog cannot supply a different asset path', () => {
  const tag = 'nightly-20261023-1234567';
  const assets = Object.fromEntries(Object.keys(boards).map(id => [
    id, { name: `miaoshell-${id}-20261023.bin`, size: 100, sha256: '0'.repeat(64) },
  ]));
  assert.equal(parseCatalog({ tag, assets }).tag, tag);
  assets.xiaomiao.name = '../miaoshell-xiaomiao-20261023.bin';
  assert.throws(() => parseCatalog({ tag, assets }), /列表校验失败/);
});

test('every published complete kit is bound to its board, app and non-overlapping boot regions', { skip: !build }, async () => {
  const catalog = parseCatalog(JSON.parse(await readFile(build + '/firmware/index.json')));
  if (process.env.MIAOSHELL_REQUIRE_FULL) assert.ok(Object.values(catalog.assets).every(asset => asset.install));
  for (const [id, asset] of Object.entries(catalog.assets)) {
    if (!asset.install) continue;
    const [kit, app] = await Promise.all([asset.install, asset].map(entry => readFile(build + '/firmware/' + entry.name)));
    const result = await checkInstallKit(kit, id, asset, app);
    assert.deepEqual(result.parts.map(part => part.address), [0x10000, 0x8000, 0xe000, id === 'folotoy' ? 0 : 0x1000]);
    const tampered = JSON.parse(kit);
    tampered.parts[0].address = 0x9000;
    const changed = Buffer.from(JSON.stringify(tampered));
    const assetWithChangedDigest = { ...asset, install: { ...asset.install, size: changed.length, sha256: await sha256(changed) } };
    await assert.rejects(checkInstallKit(changed, id, assetWithChangedDigest, app), /不支持的写入地址/);
    tampered.parts[0].address = id === 'folotoy' ? 0 : 0x1000;
    tampered.appSha256 = '0'.repeat(64);
    const swapped = Buffer.from(JSON.stringify(tampered));
    await assert.rejects(checkInstallKit(swapped, id, { ...asset, install: { ...asset.install, size: swapped.length, sha256: await sha256(swapped) } }, app), /不符/);
    await assert.rejects(checkInstallKit(Buffer.from(kit).fill(0), id, asset, app), /下载校验失败/);
  }
});

test('complete install rejects the wrong chip, protected devices and undersized flash', async () => {
  let partitionReads = 0;
  const fake = {
    chip: { CHIP_NAME: 'ESP32' },
    readReg: async () => 0,
    getFlashSize: async () => 4096,
    readFlash: async () => { partitionReads++; return new Uint8Array(0xc00).fill(255); },
  };
  await assert.rejects(checkInstallDevice(fake, boards.folotoy, 8192), /所选型号/);
  await assert.rejects(checkInstallDevice({ ...fake, readReg: async addr => addr === 0x3ff5a000 ? 1 << 20 : 0 }, boards.xiaomiao, 4096), /闪存加密/);
  await assert.rejects(checkInstallDevice({ ...fake, chip: { CHIP_NAME: 'ESP32-C3' }, readReg: async addr => addr === 0x60008838 ? 1 << 20 : 0 }, boards.folotoy, 8192), /安全启动/);
  await assert.rejects(checkInstallDevice({ ...fake, readReg: async () => undefined }, boards.xiaomiao, 4096), /无法确认/);
  await assert.rejects(checkInstallDevice({ ...fake, getFlashSize: async () => 2048 }, boards.xiaomiao, 4096), /容量不足/);
  assert.equal(partitionReads, 0);
  assert.equal(await checkInstallDevice(fake, boards.xiaomiao, 4096), 'blank');
  assert.equal(await checkInstallDevice({ ...fake, readFlash: async () => new Uint8Array(0xc00) }, boards.xiaomiao, 4096), 'other');
});
