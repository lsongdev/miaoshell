export const boards = {
  xiaomiao: { name: '小喵掌机', chip: 'ESP32' },
  folotoy: { name: 'FoloToy', chip: 'ESP32-C3', preserveFactoryIdentity: true },
  matrixbit: { name: 'Matrix:bit', chip: 'ESP32' },
  'm5stick-c': { name: 'M5StickC（原版）', chip: 'ESP32' },
  'm5stack-core': { name: 'M5Stack Core（ESP32）', chip: 'ESP32' },
};
const layouts = {
  ESP32: { id: 0, size: 0x140000, sha: '148b959cbff1c38aa8e1d5c0ba9d612c54997b945e56a63f41223eef650653a1' },
  'ESP32-C3': { id: 5, size: 0x300000, sha: 'b8e2928b231a1557a30e42502492024a5224a468b05f2d56645e193de9e4fb8a' },
};
export const appOffset = 0x10000;
export const sha256 = async bytes => Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)), x => x.toString(16).padStart(2, '0')).join('');

export function parseCatalog(value) {
  if (!/^nightly-\d{8}-[a-f\d]{7}$/.test(value?.tag)) throw Error('固件版本信息无效');
  const date = value.tag.split('-')[1];
  if (!value.assets || Object.keys(value.assets).length !== Object.keys(boards).length) throw Error('固件列表不完整');
  for (const [id, { chip }] of Object.entries(boards)) {
    const asset = value.assets[id];
    if (asset?.name !== `miaoshell-${id}-${date}.bin` || !/^[a-f\d]{64}$/.test(asset.sha256)
      || !Number.isInteger(asset.size) || asset.size < 24 || asset.size > layouts[chip].size) {
      throw Error('固件列表校验失败');
    }
  }
  const installCount = Object.values(value.assets).filter(asset => 'install' in asset).length;
  if (installCount && installCount !== Object.keys(boards).length) throw Error('完整安装固件列表不完整');
  for (const [id, asset] of Object.entries(value.assets)) if ('install' in asset) {
    const kit = asset.install;
    if (kit?.name !== `miaoshell-${id}-${date}-flash-kit.json` || !/^[a-f\d]{64}$/.test(kit.sha256)
      || !Number.isInteger(kit.size) || kit.size < 1 || kit.size > 65536) throw Error('完整安装固件列表校验失败');
  }
  return value;
}

export async function checkImage(bytes, board, asset) {
  const layout = layouts[board.chip];
  if (bytes.length < 24 || bytes.length > layout.size || bytes[0] !== 0xe9 ||
    new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint16(12, true) !== layout.id) {
    throw Error('固件不是该芯片支持的应用镜像，已停止写入。');
  }
  if (bytes.length !== asset.size || await sha256(bytes) !== asset.sha256) {
    throw Error('固件下载校验失败，已停止写入。');
  }
}

function checkChip(loader, board) {
  if (loader.chip.CHIP_NAME !== board.chip) throw Error(`检测到 ${loader.chip.CHIP_NAME}，所选型号需要 ${board.chip}，已停止写入。`);
}

const startupSha = 'f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0';
const chipId = bytes => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint16(12, true);

export async function checkInstallKit(bytes, id, asset, app) {
  const board = boards[id], layout = layouts[board.chip];
  await checkImage(app, board, asset);
  if (!asset.install || bytes.length !== asset.install.size || await sha256(bytes) !== asset.install.sha256)
    throw Error('完整安装包下载校验失败，已停止写入。');
  const kit = JSON.parse(new TextDecoder().decode(bytes));
  if (kit.version !== 1 || kit.board !== id || kit.appSha256 !== asset.sha256 || !Array.isArray(kit.parts) || kit.parts.length !== 3)
    throw Error('安装包与所选型号或固件版本不符。');
  const bootAddress = board.chip === 'ESP32-C3' ? 0 : 0x1000;
  const expected = [bootAddress, 0x8000, 0xe000];
  const [boot, partition, startup] = kit.parts.map((part, i) => {
    if (part?.address !== expected[i] || typeof part.data !== 'string')
      throw Error('安装包包含不支持的写入地址。');
    return { address: part.address, bytes: Uint8Array.from(atob(part.data), c => c.charCodeAt(0)) };
  });
  if (boot.bytes.length < 24 || boot.bytes.length > 0x8000 - bootAddress ||
      boot.bytes[0] !== 0xe9 || chipId(boot.bytes) !== layout.id ||
      partition.bytes.length !== 0xc00 || await sha256(partition.bytes) !== layout.sha ||
      startup.bytes.length !== 0x2000 || await sha256(startup.bytes) !== startupSha)
    throw Error('安装包的引导或分区镜像不匹配。');
  // ESP image header stores flash capacity as log2(MiB) in the high nibble.
  const flashKiB = 1024 * (2 ** (boot.bytes[3] >> 4));
  if (flashKiB < (board.chip === 'ESP32-C3' ? 8192 : 4096) || flashKiB > 16384)
    throw Error('安装包的闪存容量参数不支持。');
  return { flashKiB, parts: [{ address: appOffset, bytes: app }, partition, startup, boot] };
}

export async function checkInstallDevice(loader, board, flashKiB) {
  checkChip(loader, board);
  // Read only the protection status bits used by Espressif's ESP32/ESP32-C3 tools.
  const c3 = board.chip === 'ESP32-C3';
  const crypt = await loader.readReg(c3 ? 0x60008834 : 0x3ff5a000);
  const secure = await loader.readReg(c3 ? 0x60008838 : 0x3ff5a018);
  if (![crypt, secure].every(n => Number.isInteger(n) && (n >>> 0) !== 0xffffffff))
    throw Error('无法确认设备的刷机保护状态。');
  const bits = c3 ? (crypt >>> 18) & 7 : (crypt >>> 20) & 127;
  const encrypted = [...bits.toString(2)].filter(bit => bit === '1').length % 2 !== 0;
  if (encrypted || secure & (c3 ? 1 << 20 : 0x30))
    throw Error('设备已开启安全启动或闪存加密，网页不会写入。');
  const capacity = await loader.getFlashSize(); // esptool-js 0.5.7 returns KiB
  if (!Number.isInteger(capacity) || capacity < flashKiB) throw Error('无法确认闪存容量或容量不足。');
  const partition = await loader.readFlash(0x8000, 0xc00);
  if (partition.length !== 0xc00) throw Error('无法完整读取现有分区表。');
  return partition.every(x => x === 0xff) ? 'blank'
    : await sha256(partition) === layouts[board.chip].sha ? 'compatible' : 'other';
}

export async function checkDevice(loader, board) {
  checkChip(loader, board);
  const partition = await loader.readFlash(0x8000, 0xc00);
  if (partition.length !== 0xc00 || await sha256(partition) !== layouts[board.chip].sha) {
    throw Error('设备分区与当前固件不匹配。请选择完整安装，不会写入。');
  }
  if (board.chip === 'ESP32') {
    // Only accept the known serial-install OTA selector, or fully erased OTA
    // metadata (bootloader defaults to app0). Never change the selector.
    const boot = await loader.readFlash(0xe000, 0x2000);
    if (boot.length !== 0x2000 || (!boot.every(x => x === 0xff) && await sha256(boot) !== startupSha)) {
      throw Error('设备的启动槽位与串口安装默认值不同。为避免刷到未启用的分区，请选择完整安装。');
    }
  }
}
