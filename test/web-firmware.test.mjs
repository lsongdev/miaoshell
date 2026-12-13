import test from 'node:test';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { boards, checkDevice, checkImage, parseCatalog } from '../docs/web/firmware.mjs';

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
